#include "measurement.hpp"
#include "apps/capture.hpp"
#include "apps/studio_link.hpp"
#include "layout.hpp"
#include "engine/platform/pacer.hpp"
#include "engine/core/path.hpp"
#include "editor.hpp"
#include "loading.hpp"
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif
#include <iostream>
#include <thread>
#include <sstream>
#include <memory>
#include <cstddef>
#include <array>
#include <utility>
namespace astra {
namespace {
// Help is an opt-in substitution of printable cells after any clean capture.
// The normal viewport and the help screen share the same atlas and draw pass.
void helpLines(Grid& grid,const Options& cfg,const std::string& title,double ms){
    auto row=[&](int y,const std::string& line,float level){
        if(y<0||y>=grid.rows)return;
        auto first=grid.cells.begin()+y*grid.cols;
        std::fill_n(first,grid.cols,space);
        for(int i=0;i<int(line.size())&&i<grid.cols-2;++i){
            char ch=line[i];first[i+1]=pack(ch>=32&&ch<=126?ch:'?',V(level));
        }
    };
    auto value=std::to_string(int(ms*10+.5));
    if(value.size()<2)value="0"+value;
    value.insert(value.end()-1,'.');
    row(0,title+"    /    "+cfg.quality+"    "+std::to_string(grid.cols)+" x "+std::to_string(grid.rows)+
        "    "+value+" ms    "+(cfg.paused?"paused":"playing"),1.f);
    if(grid.rows<9){row(grid.rows-1,"H hide   Esc quit",.9f);return;}
    row(grid.rows-3,"WASD move    Q/E lift    Shift fast    Drag or arrows look    Wheel or +/- zoom    Right-click inspect",.82f);
    row(grid.rows-2,"Space pause    L tour    1-9 views    ,/. next    R reset    P quality    C ink/lamps    J flyover    K capture",.82f);
    row(grid.rows-1,shellipc::connected()?
        "B library    Tab inspector    F fullscreen    F8 wallpaper    H hide help    Esc return":
        "B library    Tab inspector    F fullscreen    H hide help    Esc quit",1.f);
}
// Estimate coverage of the viewport only. No desktop image, foreground
// content or process information is read. A maximised foreground window
// leaves the taskbar visible but still covers the monitor's work area.
float covered(GLFWwindow* window){
#ifdef _WIN32
    if(glfwGetWindowAttrib(window,GLFW_FOCUSED))return 0;
    auto self=glfwGetWin32Window(window),other=GetForegroundWindow();
    if(!other||self==other||!IsWindowVisible(other)||IsIconic(other)||
       (GetWindowLongW(other,GWL_EXSTYLE)&(WS_EX_TRANSPARENT|WS_EX_LAYERED)))return 0;
    RECT scene{},front{};
    POINT origin{};
    if(!GetClientRect(self,&scene)||!ClientToScreen(self,&origin)||!GetWindowRect(other,&front))return 0;
    OffsetRect(&scene,origin.x,origin.y);
    auto bounds=[](const RECT& r){
        return layout::Bounds{int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top)};
    };
    MONITORINFO info{};info.cbSize=sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(self,MONITOR_DEFAULTTONEAREST),&info);
    return layout::coverage(bounds(scene),bounds(front),bounds(info.rcMonitor));
#else
    (void)window;return 0;
#endif
}
struct Platform {
    Platform(){
        glfwSetErrorCallback([](int n,const char* err){std::cerr<<"GLFW "<<n<<" "<<err<<"\n";});
        if(!glfwInit())throw std::runtime_error("GLFW startup failed");
    }
    ~Platform(){glfwTerminate();}
};
using Handle=std::unique_ptr<GLFWwindow,decltype(&glfwDestroyWindow)>;
struct Window {
    Handle handle{nullptr,glfwDestroyWindow};
    GLFWmonitor* monitor=nullptr;
    int width=0,height=0;
    bool full=false,grab=false;
    layout::Bounds rect,screen;
    Clock::time_point checked{};
    std::array<bool,GLFW_KEY_LAST+1> pressed{};
    double mouseX=0,mouseY=0,wheel=0;
    explicit Window(const Options& options,bool native){
        int count=0;auto monitors=glfwGetMonitors(&count);
        if(options.monitor<0||options.monitor>=count)throw std::runtime_error("Monitor index out of range");
        monitor=monitors[options.monitor];
        int x,y,w,h;glfwGetMonitorWorkarea(monitor,&x,&y,&w,&h);
        int W=std::min(w-32,options.width),H=std::min(h-64,options.height);
        if(options.hidden){W=options.width;H=options.height;}
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,2);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);glfwWindowHint(GLFW_DEPTH_BITS,0);glfwWindowHint(GLFW_STENCIL_BITS,0);
        glfwWindowHint(GLFW_SAMPLES,0);
        if(native)glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
        handle.reset(glfwCreateWindow(W,H,"Astra  /  ASCII renderer",nullptr,nullptr));
        if(!handle)throw std::runtime_error("Cannot create native preview");
        glfwSetWindowSizeLimits(handle.get(),240,150,GLFW_DONT_CARE,GLFW_DONT_CARE);
        glfwSetWindowPos(handle.get(),x+(w-W)/2,y+(h-H)/2);
        glfwSetWindowUserPointer(handle.get(),this);
        glfwSetScrollCallback(handle.get(),[](GLFWwindow* win,double,double dy){
            static_cast<Window*>(glfwGetWindowUserPointer(win))->wheel+=dy;
        });
        if(options.fullscreen&&!options.hidden)fullscreen();
        if(!native){glfwMakeContextCurrent(handle.get());glfwSwapInterval(0);}
        if(!options.hidden&&!shellipc::connected())glfwShowWindow(handle.get());
        glfwGetFramebufferSize(handle.get(),&width,&height);
    }
    bool placeOnDisplay(){
        int n=0;auto list=glfwGetMonitors(&n);
        if(!list||!n)return false;
        if(std::find(list,list+n,monitor)==list+n)monitor=list[0];
        layout::Bounds area;
        glfwGetMonitorPos(monitor,&area.x,&area.y);
        auto* mode=glfwGetVideoMode(monitor);
        if(!mode)return false;
        area.w=mode->width;area.h=mode->height;
        if(!area.valid())return false;
        if(!full||area!=screen){
            auto* w=handle.get();
            if(!full)glfwSetWindowAttrib(w,GLFW_DECORATED,GLFW_FALSE);
            glfwSetWindowMonitor(w,nullptr,area.x,area.y,area.w,area.h,GLFW_DONT_CARE);
            screen=area;
        }
        return true;
    }
    void reconcile(){
        if(!full||ms(checked)<875||glfwGetWindowAttrib(handle.get(),GLFW_ICONIFIED))return;
        checked=Clock::now();
        placeOnDisplay();
    }
    void fullscreen(){
        auto* w=handle.get();
        if(!full){
            glfwGetWindowPos(w,&rect.x,&rect.y);glfwGetWindowSize(w,&rect.w,&rect.h);
            full=placeOnDisplay();
        }else{
            int n=0;auto list=glfwGetMonitors(&n);
            auto work=[](GLFWmonitor* m){
                layout::Bounds area;glfwGetMonitorWorkarea(m,&area.x,&area.y,&area.w,&area.h);return area;
            };
            if(list&&n&&std::none_of(list,list+n,[&](auto* m){return layout::reachable(rect,work(m));}))
                rect=layout::centered(rect,work(list[0]));
            glfwSetWindowAttrib(w,GLFW_DECORATED,GLFW_TRUE);
            glfwSetWindowMonitor(w,nullptr,rect.x,rect.y,rect.w,rect.h,GLFW_DONT_CARE);
            full=false;
        }
    }
    bool down(int key)const{return glfwGetKey(handle.get(),key)==GLFW_PRESS;}
    bool edge(int key){bool cur=down(key);bool result=cur&&!pressed[key];pressed[key]=cur;return result;}
    void controls(Navigation& nav,double dt){
        auto* w=handle.get();double mx,my;glfwGetCursorPos(w,&mx,&my);
        bool drag=glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS&&glfwGetWindowAttrib(w,GLFW_FOCUSED);
        float speed=nav.speed*float(dt)*(down(GLFW_KEY_LEFT_SHIFT)||down(GLFW_KEY_RIGHT_SHIFT)?4:1);
        auto axis=[&](int a,int b){return float(down(a))-float(down(b));};
        V step=V{axis(GLFW_KEY_D,GLFW_KEY_A),axis(GLFW_KEY_E,GLFW_KEY_Q),axis(GLFW_KEY_W,GLFW_KEY_S)}*speed;
        float yaw=axis(GLFW_KEY_RIGHT,GLFW_KEY_LEFT)*float(dt),pitch=axis(GLFW_KEY_UP,GLFW_KEY_DOWN)*float(dt);
        if(drag&&grab){
            yaw+=float(mx-mouseX)*.0024f;pitch-=float(my-mouseY)*.0024f;
        }
        mouseX=mx;mouseY=my;grab=drag;
        if(yaw||pitch||len2(step)>0)nav.steer(yaw,pitch,step);
        float zoom=float(wheel)*2.5f+axis(GLFW_KEY_EQUAL,GLFW_KEY_MINUS)*float(dt)*32;
        if(zoom){
            nav.manual=true;
            if(nav.camera.ortho>0)nav.camera.ortho*=std::exp(-zoom*.02f);
            else nav.camera.fov=std::clamp(nav.camera.fov-zoom,10.f,145.f);
        }
        wheel=0;
    }
};
struct GlyphBatch {
    struct Point {float x,y,u,v;unsigned char r,g,b,a;};
    std::vector<Point> vertices;
    GLuint tex=0;
    GlyphBatch(){glGenTextures(1,&tex);}
    ~GlyphBatch(){if(tex)glDeleteTextures(1,&tex);}
    void upload(const Atlas& a){
        glBindTexture(GL_TEXTURE_2D,tex);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        std::vector<unsigned char> bitmap(a.width*a.height*96,0);
        for(int k=0;k<95;++k)for(int j=0;j<a.height;++j){
            auto* ptr=a.glyph(char(32+k))+j*a.width;
            std::copy_n(ptr,a.width,bitmap.data()+((k/16*a.height+j)*16+k%16)*a.width);
        }
        glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA8,a.width*16,a.height*6,0,GL_ALPHA,GL_UNSIGNED_BYTE,bitmap.data());
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Atlas upload failed");
    }
    void draw(const Grid& grid,const Atlas& a,int width,int height){
        glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_DITHER);glDisable(GL_CULL_FACE);
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,width,height,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,tex);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        vertices.clear();vertices.reserve(grid.cells.size()*4);
        int dx=(width-grid.cols*a.width)/2,dy=(height-grid.rows*a.height)/2;
        for(int y=0;y<grid.rows;++y)for(int x=0;x<grid.cols;++x){
            Cell cell=grid.cells[y*grid.cols+x];int k=code(cell)-32;if(k<=0||k>=95)continue;
            auto emit=[&](int i,int j){
                vertices.push_back({float(dx+(x+i)*a.width),float(dy+(y+j)*a.height),(k%16+i)/16.f,(k/16+j)/6.f,
                    static_cast<unsigned char>(cell>>8),static_cast<unsigned char>(cell>>16),static_cast<unsigned char>(cell>>24),255});
            };
            emit(0,0);emit(1,0);emit(1,1);emit(0,1);
        }
        if(!vertices.empty()){
            glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
            glVertexPointer(2,GL_FLOAT,sizeof(Point),&vertices.front().x);
            glTexCoordPointer(2,GL_FLOAT,sizeof(Point),&vertices.front().u);
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Point),&vertices.front().r);
            glDrawArrays(GL_QUADS,0,GLsizei(vertices.size()));
            glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
        }
        glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);
    }
    void check(const Grid& g,const Atlas& a,int w,int h){
        auto ref=raster(g,a,w,h);std::vector<unsigned char> back(ref.size());
        glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,back.data());
        int delta=0;Size leak=0;
        for(int j=0;j<h;++j)for(int i=0;i<3*w;++i){
            int p=back[(h-1-j)*w*3+i],q=ref[j*w*3+i];
            delta=std::max(delta,std::abs(p-q));leak+=q==0&&p>1;
        }
        std::cerr<<"Backbuffer vs. glyph atlas: maximum channel difference "<<delta<<", excess ink "<<leak<<"\n";
        if(delta>1||leak)throw std::runtime_error("Non-glyph pixels detected");
    }
};
}

int desktop(Options o){
    Platform platform;
    bool native=false;
#ifdef ASTRA_GPU
    native=o.device!="cpu"&&!o.gl&&glfwVulkanSupported();
#endif
    auto viewWindow=std::make_unique<Window>(o,native);
    automaticPitch(o,viewWindow->width,viewWindow->height);
    if(native)o.nativeWindow=viewWindow->handle.get();
    std::unique_ptr<GlyphBatch> batch;
    std::unique_ptr<Inspector> panel;
    std::unique_ptr<Studio> live;
    Shelf shelf;
    std::shared_ptr<const Visit> pendingVisit;
    std::string expected,otherProject;
    int switches=0,frameInScene=0;
    auto task=std::make_unique<Loading>(o);
    auto editor=[&](bool toggle){
        if(!panel){
            panel=std::make_unique<Inspector>(live?live->options:o,viewWindow->handle.get());
            if(live)panel->attach(*live);
        }else if(toggle||!panel->visible())panel->toggle();
    };
    if(o.editor)editor(false);
    Atlas atlas;
    Governor governor;
    Pacer pacer;DesktopLog log;log.enabled=!o.report.empty();
    LiveCaptures captures;
    const int requestedFrame=o.captureFrame?o.captureFrame:o.frames;
    auto receive=[&](std::string& note){
        if(captures.poll(note)){
            if(note.starts_with("Capture failed"))std::cerr<<note<<'\n';
            shellipc::event("capture",note);
        }
    };
    std::string priorTitle,stage;
    Clock::time_point begin=Clock::now(),last=begin,shown{},uiLast{},movieLast{};
    int count=0,exercise=0;bool right=false,started=false,quitting=false;
    auto drawEditor=[&](const std::string& status){
        if(!panel||!panel->visible())return;
        bool snap=o.frames&&count+1==o.frames&&status.empty()&&!o.uiSnapshot.empty();
        if(!snap&&ms(uiLast)<12)return;
        uiLast=Clock::now();
        panel->draw(live.get(),status,snap?o.uiSnapshot:fs::path{});
        if(snap)o.uiSnapshot.clear();
    };
    auto refresh=[&]{
        auto& v=*live;auto& cfg=v.options;
        cfg.makeAtlas(atlas);
        if(!native){
            if(!batch)batch=std::make_unique<GlyphBatch>();
            batch->upload(atlas);
        }
        v.fontChanged=false;v.changed();
    };
    while(!interrupted&&!glfwWindowShouldClose(viewWindow->handle.get())){
        glfwPollEvents();
        auto& win=*viewWindow;auto* window=win.handle.get();
        auto request=shellipc::command();
        if(win.down(GLFW_KEY_ESCAPE)||request=="stop")break;
        if(shellipc::connected()&&win.edge(GLFW_KEY_B)){shellipc::event("library");break;}
        win.reconcile();
        if(win.edge(GLFW_KEY_TAB))editor(true);
        if(!shellipc::connected()&&win.edge(GLFW_KEY_B)){editor(false);panel->library();}
        if(task){
            auto label=task->message();
            if(stage!=label){stage=label;shellipc::event("stage",label);}
            glfwSetWindowTitle(window,("Astra   /   "+label).c_str());
            drawEditor(label);
            if(panel&&panel->cancelled()){task->cancel();quitting=!live;}
            if(!task->available()){glfwWaitEventsTimeout(.008);continue;}
            if(quitting)break;
            try{live=task->take();}
            catch(const std::exception& e){
                task.reset();
                if(o.testSwitches)throw;
                if(live){
                    // Leave the last good graph and its undo history intact.
                    live->session=std::make_unique<Session>(*live->world,live->options);
                    live->note=e.what();live->changed();
                    glfwSetWindowTitle(window,"Astra");last=Clock::now();continue;
                }
                if(!native||o.validation||o.device!="auto")throw;
                std::cerr<<"Windowed Vulkan unavailable. "<<e.what()<<"\n";
                panel.reset();native=false;o.nativeWindow=nullptr;
                viewWindow=std::make_unique<Window>(o,false);
                if(o.editor)editor(false);
                task=std::make_unique<Loading>(o);continue;
            }
            frameInScene=0;
            if(otherProject!=libraryKey(live->options))live->returnTo=otherProject;
            priorTitle.clear();task.reset();refresh();governor.reset(live->options.adaptive&&live->session->renderer->slots()==1?3:0);
            if(panel)panel->attach(*live);
            live->full=win.full;
            std::cerr<<live->timing.device<<" / "<<(native?"Vulkan glyph swapchain":reinterpret_cast<const char*>(glGetString(GL_RENDERER)))<<"\n";
            shellipc::event("device",live->timing.device);
            if(!started){started=true;begin=Clock::now();}
            last=Clock::now();shown={};uiLast={};
        }
        auto& v=*live;
        auto& cfg=v.options;
        auto& scene=*v.world;
        auto& nav=v.camera;
        auto& session=*v.session;
        auto& timing=v.timing;
        receive(v.note);
        if(request=="pause"||request=="resume"){cfg.paused=request=="pause";v.changed(false);}
        if(request=="reset"){nav=Navigation(scene,cfg);v.changed();}
        if(request=="focus"||request=="fullscreen"||request=="windowed"){
            if(request!="focus")v.full=request=="fullscreen";
            if(!o.hidden){glfwRestoreWindow(window);glfwFocusWindow(window);}
        }
        if(request=="inspector")editor(true);
        if(request.starts_with("camera ")){
            auto id=request.substr(7);
            if(std::any_of(scene.paths.begin(),scene.paths.end(),[&](auto& p){return p.id==id;}))v.jump(id);
        }
        if(shellipc::connected()&&win.edge(GLFW_KEY_F8)){
            shellipc::event("wallpaper",scene.path(cfg.preset).id);break;
        }
        auto now=Clock::now();
        double dt=std::min(cfg.wallpaperMode?.25:.12,std::chrono::duration<double>(now-last).count());last=now;
        if(o.duration&&!o.loop&&!v.movie&&ms(begin)>=o.duration*1000)break;
        if(o.inspectorTest&&!v.movie&&exercise<12&&panel){panel->exercise(v,exercise++);uiLast={};}
        drawEditor({});
        if(o.testSwitches){
            if(frameInScene==0){
                std::string key=libraryKey(cfg);
                if(!expected.empty()&&expected!=key)throw std::runtime_error("Wrong scene after library switch");
                if(auto previous=shelf.get(key)){
                    auto& checkpoint=*previous->state;
                    if(checkpoint.climate.wind!=scene.climate.wind||checkpoint.hydrology.flow!=scene.hydrology.flow||
                       cfg.tight!=previous->options.tight||checkpoint.objects.at(0).tint!=scene.objects[0].tint||
                       len2(nav.camera.eye-previous->camera.camera.eye)>1.e-8f||cfg.preset!=previous->options.preset)
                        throw std::runtime_error("Scene checkpoint was lost");
                }else{
                    scene.climate.wind=.643f;scene.hydrology.flow=.731f;scene.objects[0].tint=.82f;cfg.paused=true;
                    nav.steer(.027f,0,{});v.changed();
                }
                std::cerr<<"Visit "<<switches<<" / "<<key<<" / "<<scene.triangleCount()<<" triangles\n";
            }
            if(frameInScene==2&&switches<o.testSwitches){
                auto items=catalogue(cfg.resources);
                if(items.size()<2)throw std::runtime_error("Two library entries required for switch test");
                auto id=libraryKey(cfg);
                auto next=std::find_if(items.begin(),items.end(),[&](auto& item){return item.id==id;});
                if(next==items.end()||++next==items.end())next=items.begin();
                expected=next->id;v.visit=expected;
                ++switches;
            }
        }
        if(!v.visit.empty()){
            auto name=std::exchange(v.visit,{});
            try{
                auto resume=shelf.get(name);
                Options next=resume?resume->options:openScene(cfg,name);
                if(libraryKey(cfg)!=name){
                    auto entries=catalogue(cfg.resources);
                    bool known=std::any_of(entries.begin(),entries.end(),[&](auto& item){return item.id==libraryKey(cfg);});
                    if(!known)otherProject=libraryKey(cfg);
                    shelf.store(cfg,nav,&scene);
                    v.replacement=std::move(next);pendingVisit=std::move(resume);
                }
            }catch(const std::exception& e){
                if(o.testSwitches)throw;
                v.note=e.what();
            }
        }
        if(v.replacement){
            v.movie.reset();
            // One Volk dispatch table per process. Destroy the old device
            // before starting the next one, retaining the editable graph.
            v.session.reset();
            task=std::make_unique<Loading>(std::move(*v.replacement),std::exchange(pendingVisit,{}));
            v.replacement.reset();continue;
        }
        if(v.fontChanged)refresh();
        if(v.materialChanged){session.renderer->updateMaterials();v.materialChanged=false;}
        int w,h;glfwGetFramebufferSize(window,&w,&h);
        bool drawable=w>=atlas.width&&h>=atlas.height&&!glfwGetWindowAttrib(window,GLFW_ICONIFIED);
        if(w!=win.width||h!=win.height){
            v.changed();win.width=w;win.height=h;
            if(cfg.dense&&drawable&&!v.movie){
                automaticPitch(cfg,w,h);
                if(cfg.glyphW!=atlas.width||cfg.glyphH!=atlas.height)refresh();
            }
        }
        session.loopSeconds=cfg.duration>0?float(cfg.duration):scene.path(cfg.preset).seconds;
        auto present=[&](const Grid& g,const Atlas& a,bool proof){
            if(native)return session.renderer->present(g,a,w,h,proof);
            batch->draw(g,a,w,h);if(proof)batch->check(g,a,w,h);
            glfwSwapBuffers(window);return true;
        };
        float aspect=cfg.aspect>0?cfg.aspect:float(atlas.height)/atlas.width;
        if(v.still){
            v.still=false;
            try{
                Options snap=cfg;
                targetPitch(snap);
                Atlas still;
                bool resize=snap.glyphW!=atlas.width||snap.glyphH!=atlas.height;
                if(resize)snap.makeAtlas(still);
                auto& type=resize?still:atlas;
                float ratio=snap.aspect>0?snap.aspect:float(type.height)/type.width;
                snap.cols=snap.width/type.width;snap.rows=snap.height/type.height;snap.time=nav.time;
                session.cut=true;
                auto out=session.frame(View(nav.camera,snap.cols,snap.rows,ratio),type,snap.settings,nav.time,nav.phase(scene,cfg));
                save(out.grid,type,snap,v.stillPath);v.note="Saved "+paths::utf8(v.stillPath);
            }catch(const std::exception& e){v.note=e.what();}
            v.changed();
        }
        if(v.video){
            v.video=false;
            try{
                Options movie=cfg;movie.output=v.moviePath;movie.duration=v.movieSeconds;movie.loop=v.movieLoop;
                movie.cols=movie.rows=movie.frames=0;movie.time=0;targetPitch(movie);
                movie.eye.reset();movie.target.reset();movie.up.reset();
                if(!movie.tour){
                    auto c=nav.camera;movie.eye=c.eye;movie.target=c.target;movie.up=c.up;
                    movie.ortho=c.ortho;movie.fov=c.fov;
                }
                v.movie=std::make_unique<Export>(movie,session);movieLast={};
                if(!native)batch->upload(v.movie->font());
            }catch(const std::exception& e){v.movie.reset();v.note=e.what();if(!native)batch->upload(atlas);}
        }
        if(v.movie){
            try{
                if(panel&&panel->cancelled()){v.note="Export cancelled.";v.movie.reset();}
                else if(v.movie->tick()){v.note="Saved "+paths::utf8(v.moviePath);v.movie.reset();}
                else{
                    auto& type=v.movie->font();
                    auto& g=v.movie->preview();
                    if(drawable&&w>=type.width&&h>=type.height&&!g.cells.empty()&&ms(movieLast)>125){
                        movieLast=Clock::now();
                        if(w>=g.cols*type.width&&h>=g.rows*type.height)present(g,type,false);
                        else{
                            // A bounded lower-density preview samples actual
                            // output cells. The encoder gets the complete grid.
                            int stride=std::max((g.cols*type.width+w-1)/w,(g.rows*type.height+h-1)/h);
                            Grid small;small.reset(std::max(1,g.cols/stride),std::max(1,g.rows/stride));
                            for(int y=0;y<small.rows;++y)for(int x=0;x<small.cols;++x)
                                small.cells[y*small.cols+x]=g.cells[y*stride*g.cols+x*stride];
                            present(small,type,false);
                        }
                    }
                    continue;
                }
            }catch(const std::exception& e){v.note=e.what();v.movie.reset();}
            if(cfg.dense&&drawable)automaticPitch(cfg,w,h);
            if(atlas.width!=cfg.glyphW||atlas.height!=cfg.glyphH)refresh();
            else if(!native)batch->upload(atlas);
            v.changed();last=Clock::now();shown={};continue;
        }

        if(!drawable){glfwWaitEventsTimeout(.06);v.changed();shown={};continue;}
        float obscured=cfg.quiet&&!cfg.hidden&&!cfg.frames?covered(window):0;
        int limit=layout::frameLimit(cfg.fps,obscured);
        if(!limit){glfwWaitEventsTimeout(.18);last=Clock::now();shown={};v.changed();continue;}
        if(win.edge(GLFW_KEY_F))v.full=!win.full;
        if(win.full!=v.full){win.fullscreen();v.full=win.full;v.changed();continue;}
        if(win.edge(GLFW_KEY_SPACE)){cfg.paused=!cfg.paused;v.changed(false);}
        if(win.edge(GLFW_KEY_H)){cfg.hud=!cfg.hud;v.changed(false);}
        if(win.edge(GLFW_KEY_R)){nav=Navigation(scene,cfg);v.changed();}
        if(win.edge(GLFW_KEY_L)){cfg.tour=nav.manual||!cfg.tour;nav.manual=!cfg.tour;v.changed();}
        if(win.edge(GLFW_KEY_COMMA))v.jump(nextPath(scene,cfg,-1));
        if(win.edge(GLFW_KEY_PERIOD))v.jump(nextPath(scene,cfg,1));
        if(win.edge(GLFW_KEY_J)&&watchPassage(cfg,session,nav))v.changed();
        bool cycle=win.edge(GLFW_KEY_C);
        if(cycle&&scene.climate.enabled){scene.climate.beacons=!scene.climate.beacons;v.changed();}
        else if(cycle){auto& pal=cfg.settings.ascii.palette;pal=Palette((U(pal)+1)%4);v.changed(false);}
        if(win.edge(GLFW_KEY_P)){
            quality(cfg,cfg.quality=="performance"?"quality":cfg.quality=="quality"?"fine":"performance");v.changed();governor.reset();
        }
        for(int i=0;i<std::min(9,int(scene.paths.size()));i++)if(win.edge(GLFW_KEY_1+i))v.jump(scene.paths[i].id);
        bool mouse=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS&&glfwGetWindowAttrib(window,GLFW_FOCUSED);
        bool picking=mouse&&!right;right=mouse;
        Camera prior=nav.camera;
        win.controls(nav,dt);if(!picking)nav.update(scene,cfg,dt);
        bool capture=win.edge(GLFW_KEY_K)||request=="capture";
        v.dirty|=len2(nav.camera.eye-prior.eye)+len2(nav.camera.target-prior.target)>1.e-12f||prior.fov!=nav.camera.fov||prior.ortho!=nav.camera.ortho||capture||picking;
        if(!cfg.paused||v.dirty||cfg.frames){
            int cols=std::min(1024,w/atlas.width),rows=std::min(512,h/atlas.height);
            auto mark=Clock::now();
            session.cut|=v.cut;v.cut=false;
            if(!cfg.adaptive)governor.reset();
            auto effective=governor.effective(cfg.settings,cfg.minSamples,scene.usesOptics());
            auto output=session.frame(View(nav.camera,cols,rows,aspect),atlas,effective,nav.time,nav.phase(scene,cfg),picking);
            double renderMs=ms(mark);
            auto& grid=output.grid;
            if(picking){
                int ww,wh;double x,y;glfwGetWindowSize(window,&ww,&wh);glfwGetCursorPos(window,&x,&y);
                int col=int(std::floor((x*w/std::max(1,ww)-(w-cols*atlas.width)/2)/atlas.width));
                int row=int(std::floor((y*h/std::max(1,wh)-(h-rows*atlas.height)/2)/atlas.height));
                if(col>=0&&col<cols&&row>=0&&row<rows&&!output.features.empty()){
                    U id=output.features[row*cols+col].tag.x;
                    if(id){editor(false);panel->select(scene,id-1);}
                    else v.note="No surface at this cell.";
                }
            }
            // Publish a scheduled shot only once the swapchain accepted its
            // frame. On a resize it can instead request a redraw of this index.
            const bool scheduled=count+1==requestedFrame&&!o.output.empty();
            Grid clean;
            if(cfg.hud){
                if(capture||scheduled)clean=grid;
                helpLines(grid,cfg,scene.path(cfg.preset).title,renderMs);
            }
            bool proof=cfg.diagnostics&&(!frameInScene||count+1==cfg.frames||cfg.resizeTest);
            mark=Clock::now();
            if(!present(grid,atlas,proof)){v.changed();continue;}
            double presentationMs=ms(mark);
            if(!count&&shellipc::connected()&&!o.hidden)glfwShowWindow(window);
            if(shellipc::connected())shellipc::state(cfg,scene.path(cfg.preset).id,win.full);
            if(capture||scheduled){
                const Grid& shot=cfg.hud?clean:grid;
                if(scheduled)captures.submit(shot,atlas,cfg,w,h,o.output,true);
                if(capture){
                    auto file=shellipc::captureName(cfg);
                    try{
                        captures.submit(shot,atlas,cfg,w,h,file);
                        v.note="Saving "+paths::utf8(file);
                    }catch(const std::exception& e){v.note=e.what();std::cerr<<v.note<<'\n';}
                }
            }
            timing.frame=output.stats;timing.render.push(renderMs);timing.presentation.push(presentationMs);
            if(shown!=Clock::time_point{}&&ms(shown)<1500)timing.interval.push(ms(shown));
            shown=Clock::now();log.add(count,renderMs,presentationMs,begin,shown);
            timing.columns=cols;timing.rows=rows;timing.tier=governor.tier();
            if(log.enabled)log.checkpoint(count+1,ms(begin),nav.time,timing.frame,timing.tier);
            v.dirty=false;
            if(cfg.adaptive){
                double cost=output.stats.deviceMs()+output.stats.prepareMs+output.stats.poseMs;
                if(governor.update(cost>0?cost:renderMs,cfg.targetMs?cfg.targetMs:880./cfg.fps))v.changed();
            }
            if(cfg.resizeTest&&count==1)glfwSetWindowSize(window,w+83,h+47);
            if(cfg.resizeTest&&count==3)glfwSetWindowSize(window,o.width,o.height);
            if(cfg.resizeTest&&o.fullscreen&&o.hidden&&(count==5||count==7)){
                v.full=!win.full;
            }
            if(cfg.resizeTest&&o.fullscreen&&o.hidden&&count==8){
                if(win.full||w!=o.width||h!=o.height||glfwGetWindowAttrib(window,GLFW_VISIBLE))
                    throw std::runtime_error("Hidden fullscreen round trip changed the window");
                std::cerr<<"Borderless fullscreen and window restore passed\n";
            }
            auto title="Astra   /   "+scene.path(cfg.preset).title;

            if(title!=priorTitle){glfwSetWindowTitle(window,title.c_str());priorTitle=title;}
            if(o.testSwitches&&frameInScene==1){
                auto mem=resources();
                std::cerr<<"Scene memory / "<<libraryKey(cfg)<<" / working "<<mem.working
                    <<" / high "<<mem.peak<<" / device "<<output.stats.gpuBytes<<" bytes\n";
            }
            ++frameInScene;++count;if(cfg.frames&&count>=cfg.frames)break;
        }else shown={};
        auto deadline=pacer.schedule(now,governor.interval(limit));
        while(!glfwWindowShouldClose(window)&&!interrupted){
            double remain=std::chrono::duration<double>(deadline-Clock::now()).count();
            if(remain<=0)break;
            double timeout=std::min(.035,remain);
            if(pacer.wait(timeout,true))glfwPollEvents();
            else glfwWaitEventsTimeout(timeout);
            if(win.down(GLFW_KEY_ESCAPE))break;
            if(remain>.035&&!o.inspectorTest)drawEditor({});
        }
    }
    if(o.testSwitches){
        if(switches!=o.testSwitches||!live||frameInScene<2)throw std::runtime_error("Library test ended early");
        std::cerr<<"Library switch and checkpoint checks passed ("<<switches<<" transitions)\n";
    }
    const double elapsed=ms(begin);
    captures.finish();
    std::string lastNote;
    receive(live?live->note:lastNote);
    if(o.captureFrame&&count<o.captureFrame&&!interrupted)
        throw std::runtime_error("Playback ended before the requested capture");
    if(live&&count)log.publish(o,*live,count,viewWindow->width,viewWindow->height,native,elapsed);
    if(live&&live->movie)live->movie.reset();
    std::cerr<<"Presented "<<count<<" frames in "<<ms(begin)<<" ms\n";return 0;
}
}
