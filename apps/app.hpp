#pragma once
#include "engine/render/render.hpp"
#include "engine/scene/project.hpp"
#include <atomic>
#include <optional>
#include <string_view>
namespace astra {
namespace fs=std::filesystem;
enum class Colors {Auto,Mono,Basic,Indexed,True};
struct Options {
    fs::path resources,output,config,saveScene,report,input,uiSnapshot,testExportDir;
    fs::path captureDir;
    std::string activity="balanced",displayDevice;
    int idleMinutes=10,wallpaperScale=100;
    std::optional<float> stars,motion;
    std::string codec="h264";
    int crf=13,loopHistory=0,adapter=-1,minSamples=2,inspectorPage=0;
    bool inspectorTest=false,customPitch=false,dense=false,cold=false,tight=false;
    bool library=false,wallpaperMode=false,explicitFps=false;
    int testSwitches=0,captureFrame=0;
    float targetMs=0;
    Project project;
    bool metadata=false,gl=false,resizeTest=false;
    void* nativeWindow=nullptr;
    std::string command="terminal",scene="orbital-megastructure",preset="",quality="",device="auto",ramp=" .,-:;!=+_|/\\^v<>xXoH8MW#@";
    std::string weight="ExtraBold";
    fs::path font()const{return resources/"assets/fonts"/("JetBrainsMono-"+weight+".ttf");}
    std::optional<V> eye,target,up,sun;
    Settings settings;
    Generator generator;
    void makeAtlas(Atlas& atlas)const{atlas.build(font(),glyphW,glyphH,ramp,tight);}
    int width=1920,height=1080,cols=0,rows=0,glyphW=8,glyphH=14;
    int fps=30,frames=0,threads=0,monitor=0;
    double time=0,duration=0;
    float aspect=0,fov=0,ortho=0;
    bool validation=false,hidden=false,single=false,fullscreen=false,editor=false,overwrite=false,paused=false,hud=false;
    bool tour=true,quiet=false,adaptive=false,loop=false,diagnostics=false;
    Colors colors=Colors::Auto;
};
void environmentSetting(Options&,const char* medium,const char* field,float value,bool toggle=false);
void selectScene(Options&,const std::string&);
void loadOptions(Options&,const std::string&);
std::string renderSettings(const Options&);
void quality(Options&,const std::string&);
Options parse(int argc,char** argv);
void help();
inline void automaticPitch(Options& o,int width,int height){
    if(o.customPitch)return;
    bool uhd=width>3150||height>1750,medium=width>2080||height>1240;
    if(o.dense){
        o.glyphW=height>=1730?6:5;
        o.glyphH=height>=1730?10:9;
        return;
    }
    o.glyphW=uhd?10:medium?8:7;
    o.glyphH=uhd?17:medium?14:12;
}
// Output files should follow their own resolution, even on a smaller
// display. A hand-set pitch always wins, as does the legacy scene profile.
inline void targetPitch(Options& o){
    if(o.dense)automaticPitch(o,o.width,o.height);
}
void save(const Grid&,const Atlas&,const Options&,const fs::path&);
std::string ink(Cell cell,Colors color);
std::string ansi(const Grid&,Colors,bool reset=true);
Scene buildScene(const Options&,std::stop_token stop={});
std::unique_ptr<Renderer> backend(const Scene&,const Options&);
struct Session {
    const Scene& data;
    Pose pose;
    std::unique_ptr<Renderer> renderer;
    View last;
    U index=0;
    double poseMs=0;
    bool cut=true;
    float loopSeconds=60;
    Session(const Scene& s,const Options& opt):data(s),renderer(backend(s,opt)),
        loopSeconds(opt.duration>0?float(opt.duration):s.path(opt.preset).seconds){}
    void submit(const View&,const Atlas&,const Settings&,double time,float phase=-1,bool diagnostics=false,float period=0);
    Output frame(const View&,const Atlas&,const Settings&,double time,float phase=-1,bool diagnostics=false);
};
struct Navigation {
    Camera camera;
    double time=0,travel=0;
    bool manual=false;
    float speed=120;
    Navigation(const Scene&,const Options&);
    float phase(const Scene&,const Options&)const;
    void update(const Scene&,const Options&,double dt);
    void steer(float yaw,float pitch,V step);
};
extern std::atomic<bool> interrupted;
int replay(Options);
int terminal(Options);
int describeScene(const Options&);
int preview(Options);
int wallpaper(Options);
int desktop(Options);
int execute(Options);
}
