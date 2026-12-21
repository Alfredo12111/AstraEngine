#include "apps/app.hpp"
#include "apps/capture.hpp"
#include "apps/library.hpp"
#include "apps/measurement.hpp"
#include "apps/studio_link.hpp"
#include "layout.hpp"
#include "engine/core/path.hpp"
#include "engine/platform/pacer.hpp"
#include <windows.h>
#include <wtsapi32.h>
#include <iostream>
#include <thread>
#include <cwchar>

namespace astra {
namespace {
using namespace layout;
constexpr wchar_t surfaceClass[]=L"Astra.Archive.Wallpaper";
constexpr wchar_t listenerClass[]=L"Astra.Archive.Power";
constexpr auto shellTimeout=SMTO_ABORTIFHUNG|SMTO_BLOCK;

DWORD processOf(HWND w){
    DWORD pid=0;if(w)GetWindowThreadProcessId(w,&pid);
    return pid;
}
Bounds bounds(RECT r){return {int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top)};}
struct Display {
    std::wstring name;
    Bounds area;
    bool primary;
};
BOOL CALLBACK findDisplay(HMONITOR monitor,HDC,LPRECT,LPARAM lp){
    auto& result=*reinterpret_cast<std::vector<Display>*>(lp);
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    if(GetMonitorInfoW(monitor,&info)){
        Display item{info.szDevice,bounds(info.rcMonitor),(info.dwFlags&MONITORINFOF_PRIMARY)!=0};
        if(item.primary)result.insert(result.begin(),item);
        else result.push_back(item);
    }
    return TRUE;
}
Display target(const Options& o){
    std::vector<Display> available;
    EnumDisplayMonitors(nullptr,nullptr,findDisplay,reinterpret_cast<LPARAM>(&available));
    if(!o.displayDevice.empty()){
        auto name=paths::asPath(o.displayDevice).native();
        for(auto& item:available)if(item.name==name)return item;
    }else if(Size(o.monitor)<available.size())return available[o.monitor];
    throw std::runtime_error("The selected display was disconnected. Choose an available display.");
}

struct Layer {
    HWND host=nullptr,icons=nullptr,base=nullptr;
    bool raised=false;
    bool valid()const{
        auto pid=processOf(GetShellWindow());
        return pid&&IsWindow(host)&&IsWindow(icons)&&IsWindow(base)&&
            processOf(host)==pid&&processOf(icons)==pid&&processOf(base)==pid;
    }
};
bool ahead(HWND top,HWND bottom){
    for(int i=0;i<2048&&top;++i){
        if(top==bottom)return true;
        top=GetWindow(top,GW_HWNDNEXT);
    }
    return false;
}
BOOL CALLBACK findLegacy(HWND window,LPARAM ptr){
    auto& result=*reinterpret_cast<Layer*>(ptr);
    HWND icons=FindWindowExW(window,nullptr,L"SHELLDLL_DefView",nullptr);
    if(!icons||processOf(window)!=processOf(GetShellWindow()))return TRUE;
    HWND worker=FindWindowExW(nullptr,window,L"WorkerW",nullptr);
    while(worker){
        if(processOf(worker)==processOf(window)&&IsWindowVisible(worker)&&
           !FindWindowExW(worker,nullptr,L"SHELLDLL_DefView",nullptr)){
            result={worker,icons,worker,false};return FALSE;
        }
        worker=FindWindowExW(nullptr,worker,L"WorkerW",nullptr);
    }
    return TRUE;
}

// Windows has no public animated-wallpaper API. Only adopt a known Explorer
// hierarchy. Do not change the user's wallpaper, move icons, hide WorkerW,
// replace Explorer's window procedure or fall back to a top-level window.
Layer locate(){
    auto progman=FindWindowW(L"Progman",nullptr);
    if(!progman||processOf(progman)!=processOf(GetShellWindow()))
        throw std::runtime_error("Windows Explorer is unavailable. Try a PNG or video export.");
    DWORD_PTR reply=0;
    bool raised=(GetWindowLongPtrW(progman,GWL_EXSTYLE)&WS_EX_NOREDIRECTIONBITMAP)!=0;
    SendMessageTimeoutW(progman,0x052c,0x0d,1,shellTimeout,850,&reply);
    for(int i=0;i<12;++i){
        Layer result;
        if(raised){
            auto icons=FindWindowExW(progman,nullptr,L"SHELLDLL_DefView",nullptr);
            auto worker=FindWindowExW(progman,nullptr,L"WorkerW",nullptr);
            if(icons&&worker&&ahead(icons,worker))result={progman,icons,worker,true};
        }else EnumWindows(findLegacy,reinterpret_cast<LPARAM>(&result));
        if(result.valid())return result;
        if(i==4)SendMessageTimeoutW(progman,0x052c,0,0,shellTimeout,850,&reply);
        Sleep(35);
    }
    throw std::runtime_error("Explorer did not expose a layer behind desktop icons. Export a still or video instead.");
}

struct Surface {
    Layer layer;
    HWND window=nullptr;
    Bounds screen;
    BITMAPINFO bitmap{};
    std::vector<U> pixels;
    int width=0,height=0;
    bool failed=false,visible=false;
    static LRESULT CALLBACK handle(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(w,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        auto self=reinterpret_cast<Surface*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCHITTEST)return HTTRANSPARENT;
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_PAINT&&self){
            PAINTSTRUCT paint{};
            auto dc=BeginPaint(w,&paint);
            if(dc&&!self->pixels.empty()){
                auto result=StretchDIBits(dc,0,0,self->screen.w,self->screen.h,0,0,self->width,self->height,
                    self->pixels.data(),&self->bitmap,DIB_RGB_COLORS,SRCCOPY);
                if(result==int(GDI_ERROR))self->failed=true;
            }
            EndPaint(w,&paint);return 0;
        }
        if(msg==WM_NCDESTROY&&self)self->window=nullptr;
        return DefWindowProcW(w,msg,wp,lp);
    }
    void destroy(){
        if(window&&IsWindow(window))DestroyWindow(window);
        window=nullptr;visible=false;
    }
    ~Surface(){destroy();}
    void attach(Bounds area){
        destroy();layer=locate();
        screen=area;
        auto flags=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
        if(layer.raised)flags|=WS_EX_LAYERED;
        window=CreateWindowExW(flags,surfaceClass,L"Astra",WS_CHILD|WS_CLIPSIBLINGS,
            0,0,1,1,layer.host,nullptr,GetModuleHandleW(nullptr),this);
        if(!window)throw std::runtime_error("Cannot create an Explorer wallpaper child ("+std::to_string(GetLastError())+").");
        if(layer.raised&&!SetLayeredWindowAttributes(window,0,255,LWA_ALPHA))
            throw std::runtime_error("Windows refused a layered wallpaper surface.");
        place(false);
    }
    bool ordered()const{
        if(!window||GetParent(window)!=layer.host||!layer.valid())return false;
        return layer.raised?(ahead(layer.icons,window)&&ahead(window,layer.base)):
            ahead(GetAncestor(layer.icons,GA_ROOT),layer.host);
    }
    bool positioned()const{
        RECT frame{};
        return window&&GetWindowRect(window,&frame)&&bounds(frame)==screen&&(!visible||IsWindowVisible(window));
    }
    void place(bool show){
        POINT p{screen.x,screen.y};
        if(!ScreenToClient(layer.host,&p)||!SetWindowPos(window,layer.raised?layer.icons:HWND_TOP,
                p.x,p.y,screen.w,screen.h,SWP_NOACTIVATE|(show?SWP_SHOWWINDOW:0))||!ordered())
            throw std::runtime_error("Windows could not verify the wallpaper under the icons. Choose Export for a fallback.");
        if(show){
            RECT actual{};
            if(!IsWindowVisible(window)||!GetWindowRect(window,&actual)||bounds(actual)!=screen)
                throw std::runtime_error("Desktop wallpaper bounds did not match the selected monitor.");
        }
        visible=show;
    }
    void present(const Grid& grid,const Atlas& font,int w,int h){
        width=w;height=h;
        auto& header=bitmap.bmiHeader;
        header.biSize=sizeof(header);header.biWidth=w;header.biHeight=-h;
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        rasterBgrx(grid,font,w,h,pixels);
        if(!visible)place(true);
        if(!RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE|RDW_UPDATENOW)||failed)
            throw std::runtime_error("Windows could not update the wallpaper surface.");
    }
    float occlusion()const{
        auto fg=GetForegroundWindow();
        if(!fg||fg==GetShellWindow()||fg==layer.host||fg==GetAncestor(layer.icons,GA_ROOT)||
           fg==window||!IsWindowVisible(fg)||IsIconic(fg))return 0;
        if(GetWindowLongPtrW(fg,GWL_EXSTYLE)&WS_EX_TRANSPARENT)return 0;
        RECT frame{};
        if(!GetWindowRect(fg,&frame))return 0;
        return coverage(screen,bounds(frame),screen);
    }
};

void windowClass(const wchar_t* name,WNDPROC proc){
    WNDCLASSEXW type{};
    type.cbSize=sizeof(type);type.hInstance=GetModuleHandleW(nullptr);
    type.lpszClassName=name;type.lpfnWndProc=proc;
    if(!RegisterClassExW(&type)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register the desktop wallpaper surface.");
}

struct Watch {
    HWND receiver=nullptr;
    HPOWERNOTIFY power=nullptr;
    bool suspended=false,blank=false,locked=false,check=true,usingBattery=false,inactive=false;
    static LRESULT CALLBACK handle(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(w,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        auto self=reinterpret_cast<Watch*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(!self)return DefWindowProcW(w,msg,wp,lp);
        if(msg==WM_DISPLAYCHANGE||msg==WM_SETTINGCHANGE)self->check=true;
        if(msg==WM_POWERBROADCAST){
            if(wp==PBT_APMSUSPEND)self->suspended=true;
            if(wp==PBT_APMRESUMEAUTOMATIC||wp==PBT_APMRESUMESUSPEND){
                self->suspended=false;self->check=true;
            }
            if(wp==PBT_POWERSETTINGCHANGE&&lp){
                auto value=reinterpret_cast<const POWERBROADCAST_SETTING*>(lp);
                if(value->DataLength==sizeof(DWORD)&&IsEqualGUID(value->PowerSetting,GUID_CONSOLE_DISPLAY_STATE))
                    self->blank=value->Data[0]==0;
            }
            return TRUE;
        }
        if(msg==WM_WTSSESSION_CHANGE){
            if(wp==WTS_SESSION_LOCK||wp==WTS_CONSOLE_DISCONNECT)self->locked=true;
            if(wp==WTS_SESSION_UNLOCK||wp==WTS_CONSOLE_CONNECT){self->locked=false;self->check=true;}
        }
        if(msg==WM_CLOSE||msg==WM_ENDSESSION){interrupted=true;return 0;}
        return DefWindowProcW(w,msg,wp,lp);
    }
    Watch(){
        windowClass(surfaceClass,Surface::handle);
        windowClass(listenerClass,handle);
        receiver=CreateWindowExW(WS_EX_TOOLWINDOW,listenerClass,L"Astra wallpaper events",WS_POPUP,
            0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),this);
        if(!receiver)throw std::runtime_error("Cannot monitor power changes.");
        power=RegisterPowerSettingNotification(receiver,&GUID_CONSOLE_DISPLAY_STATE,DEVICE_NOTIFY_WINDOW_HANDLE);
        WTSRegisterSessionNotification(receiver,NOTIFY_FOR_THIS_SESSION);
        if(!power)std::cerr<<"Display power notifications unavailable\n";
    }
    ~Watch(){
        if(power)UnregisterPowerSettingNotification(power);
        WTSUnRegisterSessionNotification(receiver);DestroyWindow(receiver);
    }
    void poll(){
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)interrupted=true;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    void update(int minutes){
        LASTINPUTINFO info{};info.cbSize=sizeof(info);
        inactive=minutes>0&&GetLastInputInfo(&info)&&GetTickCount()-info.dwTime>=DWORD(minutes)*60000u;
        SYSTEM_POWER_STATUS supply{};
        usingBattery=GetSystemPowerStatus(&supply)&&supply.ACLineStatus==0;
    }
    bool asleep()const{return suspended||locked||blank;}
};
const char* reason(Saving saving){
    switch(saving){
        case Saving::Sleep:return "Display asleep";
        case Saving::Hidden:return "Desktop covered";
        case Saving::Covered:return "Reduced while covered";
        case Saving::Idle:return "Idle limit";
        case Saving::Battery:return "Battery limit";
        default:return "";
    }
}
class Ownership {
    HANDLE slot;
public:
    Ownership(){
        slot=CreateMutexW(nullptr,TRUE,L"Local\\Astra.Wallpaper.v2");
        if(!slot)throw std::runtime_error("Cannot reserve the wallpaper session.");
        if(GetLastError()==ERROR_ALREADY_EXISTS){
            CloseHandle(slot);throw std::runtime_error("An Astra wallpaper is already running. Stop it first.");
        }
    }
    ~Ownership(){ReleaseMutex(slot);CloseHandle(slot);}
};
}

int wallpaper(Options o){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(o.hidden||o.fullscreen||o.editor||o.hud)
        throw std::runtime_error("Use the desktop command for a viewer or inspector.");
    Ownership unique;
    auto output=target(o);
    auto deviceId=fs::path(output.name).u8string();
    o.displayDevice.assign(reinterpret_cast<const char*>(deviceId.data()),deviceId.size());
    // Keep the worker below the foreground application without changing its
    // process affinity or any global timer resolution.
    SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);
    shellipc::event("stage","Preparing geometry");
    auto scene=buildScene(o);
    if(shellipc::command()=="stop")return 0;
    shellipc::event("stage","Preparing render pipelines");
    Session session(scene,o);
    auto device=session.renderer->name();
    shellipc::event("device",device);
    if(shellipc::command()=="stop")return 0;
    Navigation nav(scene,o);
    Atlas font;
    Surface surface;
    Watch watch;
    Governor governor;
    Pacer pacer;
    LiveCaptures captures;
    PresentationLog log;
    log.enabled=!o.report.empty();
    std::string note;
    int count=0,cols=0,rows=0;
    bool dirty=true,shot=false;
    auto fit=[&](Bounds screen){
        o.width=screen.w*o.wallpaperScale/100;o.height=screen.h*o.wallpaperScale/100;
        automaticPitch(o,o.width,o.height);
        if(o.width<o.glyphW||o.height<o.glyphH||o.width>16384||o.height>16384||
            std::uint64_t(o.width)*o.height>67108864)
            throw std::runtime_error("Use a lower wallpaper resolution on this display.");
        if(!o.customPitch){
            o.glyphW=std::max(o.glyphW,(o.width+1023)/1024);
            o.glyphH=std::max(o.glyphH,(o.height+511)/512);
        }
        cols=o.width/o.glyphW;rows=o.height/o.glyphH;
        if(cols>1024||rows>512)throw std::runtime_error("Choose larger characters or reduce the wallpaper resolution.");
        font.build(o.font(),o.glyphW,o.glyphH,o.ramp);
        session.cut=true;dirty=true;governor.reset(session.renderer->slots()==1?3:0);
        surface.attach(screen);
    };
    shellipc::event("stage","Connecting to the desktop");
    fit(output.area);
    auto start=Clock::now(),last=start,checked=start;
    auto power=Saving::None;
    bool verified=false;
    while(!interrupted){
        watch.poll();
        auto cmd=shellipc::command();
        if(cmd=="stop"||interrupted)break;
        if(cmd=="pause"||cmd=="resume")o.paused=cmd=="pause";
        if(cmd=="reset"){nav=Navigation(scene,o);dirty=session.cut=true;}
        if(cmd=="capture")shot=dirty=true;
        if(cmd.starts_with("camera ")){
            auto id=cmd.substr(7);
            if(std::any_of(scene.paths.begin(),scene.paths.end(),[&](auto& p){return p.id==id;})){
                changeView(o,session,nav,id);dirty=true;
            }
        }
        if(captures.poll(note))shellipc::event("capture",note);
        auto now=Clock::now();
        if(o.duration&&!o.loop&&ms(start)>=1000*o.duration)break;
        if(!watch.asleep()&&(watch.check||ms(checked)>1250)){
            checked=now;watch.check=false;
            watch.update(o.idleMinutes);
            auto area=target(o).area;
            if(!surface.ordered()||area!=surface.screen||!surface.positioned()){
                fit(area);verified=false;
            }
        }
        float cover=o.activity=="always"?0:surface.occlusion();
        auto limit=wallpaperBudget(o.fps,cover,watch.asleep(),watch.inactive,watch.usingBattery,
            o.activity=="strict",o.activity=="always");
        if(power!=limit.reason){power=limit.reason;log.previous={};}
        if(count)shellipc::state(o,scene.path(o.preset).id,false,reason(power));
        if(watch.asleep()||(count&&!dirty&&(o.paused||!limit.fps))){
            MsgWaitForMultipleObjectsEx(0,nullptr,150,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            last=Clock::now();log.previous={};continue;
        }
        double dt=std::clamp(std::chrono::duration<double>(now-last).count(),0.,1.);
        last=now;
        nav.update(scene,o,count?dt:0);
        float aspect=o.aspect>0?o.aspect:float(font.height)/font.width;
        auto params=governor.effective(o.settings,o.minSamples);
        auto tick=Clock::now();
        auto frame=session.frame(View(nav.camera,cols,rows,aspect),font,params,nav.time,nav.phase(scene,o));
        double renderTime=ms(tick);
        tick=Clock::now();
        surface.present(frame.grid,font,o.width,o.height);
        double paintTime=ms(tick);
        if(!verified){
            verified=surface.ordered()&&surface.visible;
            if(!verified)throw std::runtime_error("The wallpaper lost its position under the desktop icons.");
            std::cerr<<device<<" | "<<(surface.layer.raised?"Progman layered child":"WorkerW child")
                <<" | verified under icons | "<<cols<<"x"<<rows<<" cells\n";
            shellipc::event("host",surface.layer.raised?"Progman":"WorkerW");
        }
        shellipc::state(o,scene.path(o.preset).id,false,reason(power));
        if(shot){
            auto file=shellipc::captureName(o);
            captures.submit(frame.grid,font,o,o.width,o.height,file);
            note="Saving "+paths::utf8(file);
            shot=false;
        }
        if(log.enabled)log.add(count,renderTime,paintTime,start,Clock::now());
        if(o.adaptive)governor.update(renderTime,o.targetMs>0?o.targetMs:std::min(18.,720./o.fps));
        dirty=false;
        if(++count==o.frames)break;
        auto deadline=pacer.schedule(now,governor.interval(std::max(1,limit.fps)));
        while(!interrupted){
            double remain=std::chrono::duration<double>(deadline-Clock::now()).count();
            if(remain<=0)break;
            if(!pacer.wait(std::min(.055,remain),true))
                MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(std::min(.055,remain)*1000)+1,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            watch.poll();
            if(watch.check||watch.asleep())break;
        }
    }
    surface.destroy();
    captures.finish();
    if(captures.poll(note))shellipc::event("capture",note);
    if(log.enabled&&count)log.write(o,count,ms(start),{{"backend",device},{"width",o.width},{"height",o.height},
        {"columns",cols},{"rows",rows},{"host",surface.layer.raised?"Progman":"WorkerW"},
        {"verifiedUnderIcons",verified},{"restored",!surface.window},{"scene",scene.name},
        {"preset",o.preset},{"quality",o.quality},{"cap",o.fps},{"workingBytes",resources().working}});
    return 0;
}
}
