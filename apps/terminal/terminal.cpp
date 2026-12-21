#include "engine/platform/pacer.hpp"
#include "engine/core/path.hpp"
#include "apps/library.hpp"
#include "apps/capture.hpp"
#include "apps/studio_link.hpp"
#include "apps/measurement.hpp"
#include "engine/core/performance.hpp"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#endif
namespace astra {
std::string ink(Cell c,Colors mode){
    if(mode==Colors::Mono)return {};
    int r=int(c>>8)&255,g=int(c>>16)&255,b=int(c>>24);
    if(mode==Colors::True||mode==Colors::Auto)
        return "\x1b[38;2;"+std::to_string(r)+";"+std::to_string(g)+";"+std::to_string(b)+"m";
    if(mode==Colors::Basic){
        int k=std::max({r,g,b});
        int n= k<90?90:(k>198?90:30)+((r>.64f*k)?1:0)+((g>.64f*k)?2:0)+((b>.64f*k)?4:0);
        return "\x1b["+std::to_string(n)+"m";
    }
    int idx=std::max({r,g,b})-std::min({r,g,b})<18?
        std::clamp(232+(g-3)/10,232,255):16+36*((r+25)/51)+6*((g+25)/51)+(b+25)/51;
    return "\x1b[38;5;"+std::to_string(idx)+"m";
}
static void rowString(std::string& out,const Grid& grid,int y,Colors color,int x0,int x1){
    U last=none;
    for(int x=x0;x<x1;++x){
        Cell cell=grid.cells[y*grid.cols+x];
        U rgbKey=cell>>8;
        if(color!=Colors::Mono&&code(cell)!=' '&&last!=rgbKey){out+=ink(cell,color);last=rgbKey;}
        out+=code(cell);
    }
}
std::string ansi(const Grid& g,Colors color,bool reset){
    g.verify();std::string s;
    if(color!=Colors::Mono)s+=color==Colors::True?"\x1b[48;2;0;0;0m":"\x1b[40m";
    for(int i=0;i<g.rows;++i){rowString(s,g,i,color,0,g.cols);s+='\n';}
    if(reset&&color!=Colors::Mono)s+="\x1b[0m";
    return s;
}
namespace {
void interrupt(int){interrupted=true;}
#ifdef _WIN32
BOOL WINAPI handler(DWORD code){
    if(code==CTRL_C_EVENT||code==CTRL_BREAK_EVENT){interrupted=true;return TRUE;}return FALSE;
}
#endif
struct Keys {
    int key=0;bool shift=false;
};
enum {Left=256,Right,Up,Down};
class Console {
#ifdef _WIN32
    HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE),in=GetStdHandle(STD_INPUT_HANDLE);
    DWORD outMode=0,inMode=0;
#else
    termios saved{};
    std::string pending;
#endif
    bool opened=false;
    Grid prev;
public:
    bool supports()const{
#ifdef _WIN32
        DWORD m;return GetConsoleMode(out,&m)&&GetConsoleMode(in,&m);
#else
        auto* t=std::getenv("TERM");return isatty(0)&&isatty(1)&&t&&std::string(t)!="dumb";
#endif
    }
    Colors detect()const{
        if(std::getenv("NO_COLOR"))return Colors::Mono;
#ifdef _WIN32
        return Colors::True;
#else
        auto* env=std::getenv("COLORTERM");auto* term=std::getenv("TERM");
        if(env&&(std::string(env)=="truecolor"||std::string(env)=="24bit"))return Colors::True;
        if(term&&std::string(term).find("256color")!=std::string::npos)return Colors::Indexed;
        return Colors::Basic;
#endif
    }
    void write(const std::string& v)const{
#ifdef _WIN32
        DWORD done=0;
        while(done<v.size()){
            DWORD size=0;
            if(!WriteFile(out,v.data()+done,DWORD(v.size())-done,&size,nullptr)||!size)throw std::runtime_error("Terminal write failed");
            done+=size;
        }
#else
        if(std::fwrite(v.data(),1,v.size(),stdout)!=v.size()||std::fflush(stdout))throw std::runtime_error("Terminal write failed");
#endif
    }
    bool open(Colors palette){
#ifdef _WIN32
        if(!GetConsoleMode(in,&inMode)||!GetConsoleMode(out,&outMode))return false;
        if(!SetConsoleMode(out,outMode|ENABLE_PROCESSED_OUTPUT|ENABLE_VIRTUAL_TERMINAL_PROCESSING))return false;
        if(!SetConsoleMode(in,(inMode|ENABLE_PROCESSED_INPUT|ENABLE_EXTENDED_FLAGS|ENABLE_WINDOW_INPUT)&
           ~(ENABLE_QUICK_EDIT_MODE|ENABLE_LINE_INPUT|ENABLE_ECHO_INPUT|ENABLE_MOUSE_INPUT|ENABLE_VIRTUAL_TERMINAL_INPUT))){
            SetConsoleMode(out,outMode);return false;}
        SetConsoleCtrlHandler(handler,TRUE);
#else
        if(tcgetattr(0,&saved)!=0)return false;
        auto raw=saved;raw.c_lflag&=~(ICANON|ECHO);raw.c_cc[VMIN]=0;raw.c_cc[VTIME]=0;
        if(tcsetattr(0,TCSANOW,&raw))return false;
        std::signal(SIGINT,interrupt);std::signal(SIGTERM,interrupt);
#endif
        opened=true;
        write(std::string("\x1b[?1049h\x1b[?25l")+(palette==Colors::True?"\x1b[48;2;0;0;0m":"\x1b[40m")+"\x1b[2J\x1b[H");
        return true;
    }
    ~Console(){
        if(!opened)return;
        try{write("\x1b[0m\x1b[?25h\x1b[?1049l");}catch(...){}
#ifdef _WIN32
        SetConsoleMode(out,outMode);SetConsoleMode(in,inMode);SetConsoleCtrlHandler(handler,FALSE);
#else
        tcsetattr(0,TCSANOW,&saved);
#endif
    }
    std::pair<int,int> size()const{
#ifdef _WIN32
        CONSOLE_SCREEN_BUFFER_INFO info{};if(GetConsoleScreenBufferInfo(out,&info))return {info.srWindow.Right-info.srWindow.Left+1,info.srWindow.Bottom-info.srWindow.Top+1};
#else
        winsize ws{};if(!ioctl(1,TIOCGWINSZ,&ws))return {ws.ws_col,ws.ws_row};
#endif
        return {120,45};
    }
    float aspect()const{
#ifdef _WIN32
        CONSOLE_FONT_INFOEX font{};font.cbSize=sizeof(font);
        if(GetCurrentConsoleFontEx(out,FALSE,&font)&&font.dwFontSize.X>0){
            float r=float(font.dwFontSize.Y)/font.dwFontSize.X;if(r>=1.2f&&r<=2.6f)return r;
        }
#else
        winsize ws{};if(!ioctl(1,TIOCGWINSZ,&ws)&&ws.ws_xpixel&&ws.ws_ypixel&&ws.ws_row)
            return std::clamp(float(ws.ws_ypixel)*ws.ws_col/(ws.ws_xpixel*ws.ws_row),.7f,3.5f);
#endif
        return 1.9f;
    }
    Keys key(){
#ifdef _WIN32
        INPUT_RECORD rec;DWORD avail=0,n;
        while(GetNumberOfConsoleInputEvents(in,&avail)&&avail){
            if(!ReadConsoleInputW(in,&rec,1,&n)||n==0)return {};
            if(rec.EventType!=KEY_EVENT||!rec.Event.KeyEvent.bKeyDown)continue;
            auto& k=rec.Event.KeyEvent;int v=int(k.uChar.UnicodeChar);
            switch(k.wVirtualKeyCode){
                case VK_LEFT:v=Left;break;case VK_RIGHT:v=Right;break;case VK_UP:v=Up;break;case VK_DOWN:v=Down;break;
                case VK_ESCAPE:v=27;break;
            }
            if(v>0)return {v,(k.dwControlKeyState&SHIFT_PRESSED)!=0};
        }
#else
        char bytes[64];auto n=::read(0,bytes,64);if(n>0)pending.append(bytes,Size(n));
        if(!pending.empty()){
            int k=int(pending[0]);pending.erase(0,1);
            if(k==27&&pending.size()>=2&&(pending[0]=='['||pending[0]=='O')){
                auto end=pending.find_first_of("ABCD");
                if(end!=std::string::npos){char c=pending[end];pending.erase(0,end+1);k=c=='A'?Up:c=='B'?Down:c=='C'?Right:Left;}
            }
            return {k,k>='A'&&k<='Z'};
        }
#endif
        return {};
    }
    void present(const Grid& g,Colors mode,bool hud,std::string top,std::string bottom){
        bool resize=g.cols!=prev.cols||g.rows!=prev.rows;
        std::string s;s.reserve(g.cells.size()*4);
        if(resize)s+="\x1b[2J";
        for(auto& ch:top)if(ch<32||ch>126)ch='?';
        if(hud)s+="\x1b[H\x1b[97m\x1b[2K"+top.substr(0,g.cols);
        for(int i=0;i<g.rows;++i){
            int l=0,r=g.cols;
            if(!resize){
                const Cell* a=g.cells.data()+i*g.cols;const Cell* b=prev.cells.data()+i*g.cols;
                while(l<r&&a[l]==b[l])++l;
                while(r>l&&a[r-1]==b[r-1])--r;
            }
            if(l==r)continue;
            auto start=l;
            auto span=[&](int end){
                s+="\x1b["+std::to_string(i+(hud?2:1))+";"+std::to_string(start+1)+"H";
                rowString(s,g,i,mode,start,end);
            };
            if(!resize){
                // Rewrite short gaps. Seek over long runs of identical cells.
                int skip=mode==Colors::Mono?12:5;
                for(int x=l;x<r;){
                    int a=x;
                    while(x<r&&g.cells[i*g.cols+x]==prev.cells[i*g.cols+x])++x;
                    if(x-a>=skip){if(a>start)span(a);start=x;}
                    ++x;
                }
            }
            if(start<r)span(r);
        }
        for(auto& ch:bottom)if(ch<32||ch>126)ch='?';
        if(hud)s+="\x1b["+std::to_string(g.rows+2)+";1H\x1b[97m\x1b[2K"+bottom.substr(0,g.cols);
        if(!s.empty())write(s);
        prev=g;
    }
    void invalidate(){prev={};}
};
}
// A text-only console cannot dim a glyph's strokes. Compensate before
// feature matching so that the cloud deck leaves room for the snow and
// the darker forest can silhouette against it. Keep scene settings intact.
static Settings consoleLight(Settings q,bool outdoor){
    if(outdoor&&q.ascii.uniformInk){
        q.ascii.exposure=std::max(.001f,q.ascii.exposure*.64f);
        q.ascii.contrast=std::min(3.f,q.ascii.contrast*1.61f);
    }
    return q;
}
int terminal(Options o){
    Console tty;
    bool live=!o.single&&tty.supports();
    if(o.colors==Colors::Auto)o.colors=live?tty.detect():Colors::Mono;
    if(o.aspect==0)o.aspect=live?tty.aspect():1.9f;
    o.settings.ascii.uniformInk=o.colors==Colors::Mono;
    Atlas font;font.build(o.font(),o.glyphW,o.glyphH,o.ramp);
    shellipc::event("stage","Preparing geometry");
    auto world=std::make_unique<Scene>(buildScene(o));
    auto active=std::make_unique<Session>(*world,o);Navigation nav(*world,o);
    if(shellipc::connected())shellipc::event("device",active->renderer->name());
    if(live&&!tty.open(o.colors)){live=false;o.colors=Colors::Mono;o.settings.ascii.uniformInk=true;}
    if(!live&&shellipc::connected()&&!o.single)throw std::runtime_error("The console does not support virtual terminal output.");
    if(!live){
        View view(nav.camera,o.cols?o.cols:140,o.rows?o.rows:50,o.aspect);
        auto result=active->frame(view,font,consoleLight(o.settings,world->climate.enabled),o.time,nav.phase(*world,o));
        if(o.output.empty())std::cout<<ansi(result.grid,o.colors);
        else{o.width=view.cols*font.width;o.height=view.rows*font.height;save(result.grid,font,o,o.output);}
        return 0;
    }
    auto entries=catalogue(o.resources);
    Shelf shelf;bool browsing=o.library;
    auto start=Clock::now(),then=start;
    PresentationLog log;log.enabled=!o.report.empty();
    int count=0,w0=0,h0=0;
    bool quitting=false;
    Pacer pacer;
    Governor governor;Meter draws,present;
    bool dirty=true,capture=false;std::string status;
    LiveCaptures captures;
    while(!interrupted){
        auto& session=*active;auto& scene=*world;std::string next;
        auto control=shellipc::command();
        if(control=="stop")break;
        if(!control.empty())dirty=true;
        if(control=="pause"||control=="resume")o.paused=control=="pause";
        if(control=="reset"){nav=Navigation(scene,o);session.cut=true;}
        if(control=="capture")capture=true;
        if(control.starts_with("camera ")){
            auto id=control.substr(7);
            if(std::any_of(scene.paths.begin(),scene.paths.end(),[&](auto& p){return p.id==id;}))
                changeView(o,session,nav,id);
        }
        if(captures.poll(status)){
            shellipc::event("capture",status);
            if(status.starts_with("Capture failed")&&!shellipc::connected())throw std::runtime_error(status);
            dirty=true;
        }
        auto now=Clock::now();double delta=std::chrono::duration<double>(now-then).count();then=now;
        if(o.duration&&!o.loop&&ms(start)>=o.duration*1000)break;
        for(int i=0;i<100;i++){
            auto a=tty.key();int k=a.key;if(!k)break;
            if(k>='A'&&k<='Z')k+=32;
            dirty=true;
            if(k=='b'&&shellipc::connected()){quitting=true;shellipc::event("library");break;}
            if(k=='b'||(browsing&&(k=='\r'||k=='\n'))){
                browsing=k=='b'&&!browsing;tty.invalidate();status.clear();continue;
            }
            if(browsing&&(k==Left||k==Right||k==Up||k==Down||(k>='1'&&k<='9'))){
                int choice=k-'1';
                if(k>=Left){
                    auto it=std::find_if(entries.begin(),entries.end(),[&](auto& l){return l.id==libraryKey(o);});
                    int n=int(entries.size());
                    choice=(int(it-entries.begin())+n+((k==Right||k==Down)?1:-1))%n;
                }
                if(choice>=0&&choice<int(entries.size())&&entries[choice].id!=libraryKey(o)){
                    next=entries[choice].id;break;
                }
                continue;
            }
            float step=nav.speed*(a.shift?.38f:.065f);
            switch(k){
            case 27:case 3:quitting=true;break;
            case ' ':o.paused=!o.paused;break;
            case 'h':o.hud=!o.hud;tty.invalidate();break;
            case 'r':nav=Navigation(scene,o);session.cut=true;break;
            case 'l':o.tour=nav.manual||!o.tour;nav.manual=!o.tour;session.cut=true;break;
            case 'j':watchPassage(o,session,nav);break;
            case 'c':
                if(scene.climate.enabled){scene.climate.beacons=!scene.climate.beacons;session.cut=true;}
                else o.settings.ascii.palette=Palette((U(o.settings.ascii.palette)+1)%4);
                break;
            case ',':case '.':changeView(o,session,nav,nextPath(scene,o,k=='.'?1:-1));break;
            case 'p':quality(o,o.quality=="compact"?"performance":o.quality=="performance"?"quality":o.quality=="quality"?"fine":"compact");session.cut=true;break;
            case 'k':capture=true;break;
            case '[':case ']':o.aspect=std::clamp(o.aspect+(k=='['?-.05f:.05f),.5f,4.f);session.cut=true;break;
            case '+':case '=':case '-':
                if(nav.camera.ortho>0)nav.camera.ortho=std::clamp(nav.camera.ortho*(k=='-'?1.08f:.9259259f),.01f,1.e5f);
                else nav.camera.fov=std::clamp(nav.camera.fov+(k=='-'?3.f:-3.f),10.f,145.f);
                nav.manual=true;break;
            case Left:case Right:nav.steer(k==Left?-.04f:.04f,0,{});break;
            case Up:case Down:nav.steer(0,k==Up?.04f:-.04f,{});break;
            case 'w':case 's':nav.steer(0,0,{0,0,k=='w'?step:-step});break;
            case 'q':case 'e':nav.steer(0,0,{0,k=='e'?step:-step,0});break;
            case 'a':case 'd':nav.steer(0,0,{k=='a'?-step:step,0,0});break;
            default:if(k>='1'&&k<='9'&&Size(k-'1')<scene.paths.size()){
                changeView(o,session,nav,scene.paths[k-'1'].id);
            }break;
            }
            if(quitting)break;
        }
        if(quitting)break;
        if(!next.empty()){
            const auto& entry=*std::find_if(entries.begin(),entries.end(),[&](auto& item){return item.id==next;});
            auto [columns,rows]=tty.size();
            if(columns>=8&&rows>=4)tty.write("\x1b[H\x1b[2K\x1b[97m"+("Opening "+entry.title+" ...").substr(0,columns-1));
            session.renderer->drain();
            shelf.store(o,nav,&scene);
            try{
                auto resume=shelf.get(next);
                Options candidate=resume?resume->options:openScene(o,next);
                candidate.aspect=o.aspect;candidate.colors=o.colors;
                candidate.settings.ascii.uniformInk=o.colors==Colors::Mono;
                auto other=std::make_unique<Scene>(buildScene(candidate));
                if(resume&&resume->state)resume->state->restore(*other);
                auto camera=resume?resume->camera:Navigation(*other,candidate);
                Atlas atlas;atlas.build(candidate.font(),candidate.glyphW,candidate.glyphH,candidate.ramp);
                // There can only be one active Vulkan dispatch table.
                active.reset();
                auto pipeline=std::make_unique<Session>(*other,candidate);
                o=std::move(candidate);font=std::move(atlas);nav=camera;world=std::move(other);active=std::move(pipeline);
                governor.reset();status.clear();capture=false;
            }catch(const std::exception& e){
                if(!active)active=std::make_unique<Session>(*world,o);
                status=e.what();
            }
            tty.invalidate();dirty=true;then=Clock::now();continue;
        }
        auto [tw,th]=tty.size();bool show=o.hud||browsing;
        int w=std::min(tw-1,o.cols?o.cols:640),h=std::min(th-(show?2:0),o.rows?o.rows:320);
        if(w<8||h<4){std::this_thread::sleep_for(std::chrono::milliseconds(33));continue;}
        if(w!=w0||h!=h0){dirty=true;w0=w;h0=h;session.cut=true;tty.invalidate();}
        nav.update(scene,o,std::min(delta,.25));
        if(!o.paused||dirty||o.frames){
            auto request=consoleLight(governor.effective(o.settings,o.minSamples),scene.climate.enabled);
            auto& pipeline=*session.renderer;
            // One frame of overlap during motion. Input cuts, captures, pause
            // and missed deadlines consume the latest view without stale output.
            bool overlap=pipeline.slots()>1&&!dirty&&!capture&&delta<1.55/o.fps;
            if(!overlap&&pipeline.pending())pipeline.drain();
            session.submit(View(nav.camera,w,h,o.aspect),font,request,nav.time,nav.phase(scene,o));
            if(overlap&&pipeline.pending()==1)continue;
            auto result=pipeline.take();
            double cost=session.poseMs+result.stats.deviceMs()+result.stats.prepareMs;
            draws.push(cost);
            if(o.adaptive&&governor.update(cost,o.targetMs?o.targetMs:900./o.fps))session.cut=true;
            auto terminalTick=Clock::now();
            auto& g=result.grid;
            if(capture){
                auto file=shellipc::captureName(o);
                captures.submit(g,font,o,w*font.width,h*font.height,file);
                status="Saving "+paths::utf8(file);capture=false;
            }
            auto title=(o.paused?"HOLD  ":"LIVE  ")+scene.path(o.preset).title+"   "+o.quality+"   "+std::to_string(w)+"x"+std::to_string(h)+"   "+std::to_string(int(cost+.5))+" ms  "+status;
            std::string footer="B library   WASD move   QE lift   Arrows look   Space pause   1-9 views   ,/. cycle   P quality   K save   H hide   Esc quit";
            if(scene.climate.enabled)footer="B library   J flyover   C lamps   1-9 views   ,/. cycle   WASD move   Arrows look   Space pause   K save   H hide   Esc quit";
            if(browsing){
                title="ASTRA  /  ";
                for(Size index=0;index<entries.size();++index){
                    bool here=entries[index].id==libraryKey(o);
                    title+=(here?"[":" ")+std::to_string(index+1)+" "+entries[index].title+(here?"]  ":"   ");
                }
                title+="   "+scene.path(o.preset).title;
                footer=status.empty()?"Enter open   B return   Arrows or digits preview   ,/. change view   Esc quit":status;
            }
            tty.present(g,o.colors,show,title,footer);
            if(shellipc::connected())shellipc::state(o,scene.path(o.preset).id);
            auto writeMs=ms(terminalTick);
            present.push(writeMs);
            log.add(count,cost,writeMs,start,Clock::now());
            dirty=false;++count;if(o.frames&&count>=o.frames)break;
        }
        auto goal=pacer.schedule(now,governor.interval(o.fps));
        pacer.wait(std::chrono::duration<double>(goal-Clock::now()).count(),false);
    }
    const double elapsed=ms(start);
    captures.finish();captures.poll(status);
    if(status.starts_with("Capture failed"))throw std::runtime_error(status);
    if(log.enabled&&count){
        constexpr const char* colors[]={"auto","mono","16","256","truecolor"};
        log.write(o,count,elapsed,{{"backend",active->renderer->name()},{"swapchain","terminal"},
            {"columns",w0},{"rows",h0},{"aspect",o.aspect},{"color",colors[int(o.colors)]},
            {"quality",o.quality},{"cap",o.fps},{"lastTier",governor.tier()},{"adaptive",o.adaptive},
            {"scene",world->name},{"preset",world->path(o.preset).id}});
    }
    if(o.diagnostics)std::cerr<<"Terminal "<<count<<" frames in "<<ms(start)<<" ms. Mean renderer cost "<<draws.avg()<<" ms, console output "<<present.avg()<<" ms.\n";
    return 0;
}
}
