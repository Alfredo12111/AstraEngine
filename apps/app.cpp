#include "app.hpp"
#include "engine/core/path.hpp"
#include "apps/export.hpp"
#include "engine/assets/import.hpp"
#ifdef ASTRA_GPU
#include "engine/render/vulkan/api.hpp"
#endif
#include <charconv>
#include <iostream>
#include <sstream>
#include <iomanip>
namespace astra {
std::atomic<bool> interrupted=false;
void quality(Options& o,const std::string& preset){
    auto& s=o.settings;o.quality=preset;
    s.fixedNoise=true;s.ao=0;s.bounces=1;s.spp=1;s.integrator=Integrator::Direct;
    s.ascii.mapping=Mapping::Shape;s.lod=1;s.localLights=1;s.stopError=0;s.temporal=.65f;
    if(preset=="compact"){s.samples=4;s.ascii.mapping=Mapping::Shape;s.lod=.68f;}
    else if(preset=="performance"){s.samples=4;s.ascii.mapping=Mapping::Edges;s.lod=.85f;}
    else if(preset=="quality"||preset=="wallpaper"){
        s.samples=12;s.bounces=2;s.integrator=Integrator::Reflection;s.ao=12;
        if(preset=="wallpaper"){s.spp=2;s.temporal=.72f;}
    }
    else if(preset=="fine"){s.samples=12;s.spp=3;s.bounces=2;s.integrator=Integrator::Reflection;s.ao=20;s.lod=1.35f;}
    else if(preset=="ultra"){s.samples=12;s.bounces=5;s.spp=12;s.localLights=2;s.integrator=Integrator::Path;s.lod=1.7f;s.temporal=0;}
    else throw std::runtime_error("Unknown quality "+preset);
}
void help(){
    std::cout<<R"HELP(ASTRA    /    native ASCII ray tracing

  ascii-render terminal [--columns 140 --rows 50] [--single-frame] [--mono] [--report live.json]
  ascii-render desktop [--fullscreen] [--monitor 0] [--editor] [--quiet]
  ascii-render desktop --frames 180 --capture-frame 60 --output view.png --metadata
  ascii-render render --output view.png [--metadata] [--width 1920 --height 1080]
  ascii-render export --output orbit.mp4 [--preset wallpaper --fps 30 --duration 30]
  ascii-render replay --input view.grid.json --output copy.png
  ascii-render benchmark [--frames 120 --report run.json --diagnostics --cold]
  ascii-render library | views --scene rt64 | devices | validate | help
  ascii-render wallpaper --scene rt64 --monitor 0 --fps 18 [--activity balanced|strict|always]
  ascii-render describe --scene rt64 [--output description.json]
  ascii-render preview --scene rt64 --output sample.acells [--frames 90 --fps 15]
  ascii-render desktop --library | --scene rt64 --wallpaper-mode | --scene meridian

Scene
  --scene orbital-megastructure | rt64 | crystal-cavern | studio | mirror | resonance | scene.json | model.gltf
  --preset inside-ring | crossing | axial-abyss | exterior | industrial | wallpaper
  --config presets/quality.json   --save-scene my-view.json   --seed 42
  --sectors 24..96  --rings 2..5  --lattice 2..8  --detail 0..2  --scale .125..8
  --lights 0..8  --speed 0..20  --motion 0..20  --stars 0..3  --sun x,y,z  --sun-scale N  --sky-scale N
  --eye x,y,z  --target x,y,z  --up x,y,z  --fov 5..155  --ortho HEIGHT
  --time SECONDS  --no-tour  --paused  --loop | --no-loop  --duration SECONDS  --loop-history 0..64

Water and crystals
  --sparkle 0..3 --transparency 0..3 --flow 0..3 --ripples 0..3 --falls 0..3
  --caustics 0..3 --mist 0..3 --water-visibility 20..20000 --particles 0..3 --biology 0..3
  --mist-steps 3..48 --interfaces 1..12 --[no-]reflections
  --preset confluence | forest | veil | submerged | rift | passage | drift | wallpaper

Outdoor environments
  --fog 0..4 --snow 0..4 --wind 0..4 --visibility 60..5000 --daylight .05..1.5
  --cloud-base 60..1500 --air-steps 3..48 --forest .05..2 --interval 60..3600
  --[no-]tracking --[no-]traffic --[no-]beacons --[no-]vegetation
  --preset winter | aperture | motherland | duga | reserve | formation | assembly

Rendering
  --backend auto | cpu | vulkan   --adapter N  --threads 1..24  --validation
  --quality compact | performance | quality | wallpaper | fine | ultra
  --adaptive | --fixed  --target-ms N  --min-samples 1|2|4|6|12
  --integrator direct | reflection | path  --samples 1|2|4|6|12  --spp 1..256
  --bounces 1..12  --local-lights 0..8  --ao METRES  --no-shadows  --error N
  --lod .1..16  --full-lod  --temporal 0..0.96  --no-reprojection
  --fixed-noise | --vary-noise   --diagnostics  --frames COUNT  --fps 1..144

Characters and output
  --font regular | medium | bold | heavy  --glyph-width 5..64  --glyph-height 9..112
  --tight | --no-tight   Fit tall glyphs to their ink bounds
  --aspect HEIGHT/WIDTH  --mapper density | edges | shape  --ramp " .:-=+*#%@"
  --palette silver | steel | amber | physical   --color auto | mono | 16 | 256 | truecolor
  --no-color  --exposure N  --contrast N  --edges N  --bloom N  --stability N
  --output FILE.png | .txt | .ans | .json | .mp4 | .webm  --metadata  --overwrite
  --codec h264 | h264-444 | rgb | lossless | vp9  --crf 0..51   (Windows can encode H.264 without FFmpeg)
  --codec win-h264  Force the Windows Media Foundation encoder for MP4
  --editor-page library | scene | camera | light | render | files | stats   --gl  --hud

Navigation
  WASD move   Q/E down/up   Shift faster   Arrows look   +/- zoom   Space pause
  B library   1-9 views   ,/. cycle views   R reset   L follow path   P quality   C palette or lamps   J flyover   K capture   H help
  Desktop: drag to look, wheel to zoom, right-click to inspect, Tab editor, F full screen
  Terminal: [ and ] adjust cell aspect   Esc exits. Redirects emit a single frame.
)HELP";
}
Options parse(int argc,char** argv){
    Options o;std::vector<std::string> args(argv+1,argv+argc);
    if(!args.empty()&&!args[0].starts_with('-')){o.command=args[0];args.erase(args.begin());}
    auto exe=fs::absolute(paths::asPath(argv[0])).parent_path();
    for(auto path:{exe,fs::current_path(),exe.parent_path().parent_path()})
        if(fs::exists(path/"assets/fonts/JetBrainsMono-Regular.ttf")){o.resources=path;break;}
    quality(o,o.command=="render"?"fine":o.command=="terminal"?"compact":o.command=="export"?"wallpaper":"quality");
    if(o.command=="export")o.loop=true;
    if(o.command=="desktop"||o.command=="terminal")o.adaptive=true;
    if(o.command=="wallpaper"){o.quiet=true;o.wallpaperMode=true;o.fps=18;}
    std::string requested,level;
    for(Size i=0;i+1<args.size();++i){
        if(args[i]=="--scene")requested=args[i+1];
        if(args[i]=="--config")o.config=paths::asPath(args[i+1]);
        if(args[i]=="--quality"||(args[i]=="--preset"&&(args[i+1]=="performance"||args[i+1]=="quality")))level=args[i+1];
    }
    loadOptions(o,requested);
    if(o.command=="wallpaper"&&(o.project.base=="orbital-megastructure"||o.project.base=="rt64"||o.project.base=="crystal-cavern"))o.preset="wallpaper";
    if(o.command=="export"&&o.preset.empty()&&o.project.base=="orbital-megastructure")o.preset="wallpaper";
    if(!level.empty())quality(o,level);
    for(Size i=0;i<args.size();++i){
        auto key=args[i];
        if(key=="--glyph-width"||key=="--glyph-height")o.customPitch=true;
        auto value=[&](){
            if(++i==args.size())throw std::runtime_error("Missing value for "+key);
            return args[i];
        };
        auto triple=[&](){
            std::string a=value();
            std::replace(a.begin(),a.end(),',',' ');
            V vec;char extra;std::istringstream stream(a);
            if(!(stream>>vec.x>>vec.y>>vec.z)||!valid(vec)||peak(absV(vec))>1.e6f||stream>>extra)
                throw std::runtime_error("Expected x,y,z for "+key);
            return vec;
        };
        auto number=[&](double low,double high){
            std::string a=value();double v=0;auto [end,error]=std::from_chars(a.data(),a.data()+a.size(),v);
            if(error!=std::errc{}||end!=a.data()+a.size()||!std::isfinite(v)||v<low||v>high)throw std::runtime_error("Out of range "+key+": "+a);
            return v;
        };
        auto integer=[&](int low,int high){
            double n=number(low,high);if(n!=std::trunc(n))throw std::runtime_error("Expected integer for "+key);return int(n);
        };
        auto& cfg=o.settings;auto& map=cfg.ascii;
        if(key=="--help"||key=="-h")o.command="help";
        else if(key=="--scene"||key=="--config")value();
        else if(key=="--save-scene")o.saveScene=paths::asPath(value());
        else if(key=="--capture-dir")o.captureDir=paths::asPath(value());
        else if(key=="--display-device")o.displayDevice=value();
        else if(key=="--idle-minutes")o.idleMinutes=integer(0,240);
        else if(key=="--wallpaper-scale")o.wallpaperScale=integer(35,100);
        else if(key=="--activity"){
            o.activity=value();
            if(o.activity!="balanced"&&o.activity!="always"&&o.activity!="strict")
                throw std::runtime_error("Use balanced, strict or always for wallpaper activity");
        }
        else if(key=="--motion")o.motion=float(number(0,20));
        else if(key=="--stars")o.stars=float(number(0,3));
        else if(key=="--report")o.report=paths::asPath(value());
        else if(key=="--input")o.input=paths::asPath(value());
        else if(key=="--test-export-dir")o.testExportDir=paths::asPath(value());
        else if(key=="--ui-snapshot")o.uiSnapshot=paths::asPath(value());
        else if(key=="--gl")o.gl=true;
        else if(key=="--resize-test")o.resizeTest=true;
        else if(key=="--editor")o.editor=true;
        else if(key=="--library"){o.editor=true;o.inspectorPage=6;o.library=true;}
        else if(key=="--test-library"){o.editor=true;o.inspectorPage=6;o.testSwitches=integer(1,100);}
        else if(key=="--wallpaper-mode"){o.wallpaperMode=true;o.quiet=true;o.preset="wallpaper";}
        else if(key=="--editor-page"){
            const std::array<std::string,7> pages{"scene","camera","light","render","files","stats","library"};
            auto page=value();auto it=std::find(pages.begin(),pages.end(),page);
            if(it==pages.end())throw std::runtime_error("Expected an inspector tab name");
            o.inspectorPage=int(it-pages.begin());o.editor=true;
        }
        else if(key=="--test-inspector"){o.inspectorTest=true;o.editor=true;}
        else if(key=="--quiet")o.quiet=true;
        else if(key=="--adaptive")o.adaptive=true;
        else if(key=="--fixed")o.adaptive=false;
        else if(key=="--target-ms")o.targetMs=float(number(.2,200));
        else if(key=="--min-samples")o.minSamples=integer(1,12);
        else if(key=="--adapter")o.adapter=integer(0,32);
        else if(key=="--metadata")o.metadata=true;
        else if(key=="--codec")o.codec=value();
        else if(key=="--crf")o.crf=integer(0,51);
        else if(key=="--loop-history")o.loopHistory=integer(0,64);
        else if(key=="--no-loop")o.loop=false;
        else if(key=="--stability")map.stability=float(number(0,1));
        else if(key=="--preset")o.preset=value();
        else if(key=="--quality")value();
        else if(key=="--tight")o.tight=true;
        else if(key=="--no-tight")o.tight=false;
        else if(key=="--font"){
            auto w=value();
            if(w=="heavy"||w=="ExtraBold")o.weight="ExtraBold";
            else if(w=="bold"||w=="Bold")o.weight="Bold";
            else if(w=="regular"||w=="Regular")o.weight="Regular";
            else if(w=="medium"||w=="Medium")o.weight="Medium";
            else throw std::runtime_error("Unknown font weight");
        }
        else if(key=="--eye")o.eye=triple();
        else if(key=="--target")o.target=triple();
        else if(key=="--up")o.up=triple();
        else if(key=="--sun")o.sun=triple();
        else if(key=="--sun-scale")cfg.sunScale=float(number(0,30));
        else if(key=="--sky-scale")cfg.skyScale=float(number(0,30));
        else if(key=="--speed")o.generator.speed=float(number(0,20));
        else if(key=="--scale")o.generator.scale=float(number(.125,8));
        else if(key=="--lights")o.generator.lights=float(number(0,8));
        else if(key=="--sectors")o.generator.sectors=integer(24,96);
        else if(key=="--rings")o.generator.rings=integer(2,5);
        else if(key=="--lattice")o.generator.lattice=integer(2,8);
        else if(key=="--detail")o.generator.detail=integer(0,2);
        else if(key=="--forest")o.generator.forest=float(number(.05,2));
        else if(key=="--sparkle"||key=="--transparency"||key=="--flow"||key=="--ripples"||key=="--falls"||
                key=="--caustics"||key=="--mist"||key=="--particles"||key=="--biology")
            environmentSetting(o,"hydrology",key.c_str()+2,float(number(0,3)));
        else if(key=="--water-visibility")environmentSetting(o,"hydrology","visibility",float(number(20,20000)));
        else if(key=="--mist-steps")environmentSetting(o,"hydrology","steps",float(integer(3,48)));
        else if(key=="--interfaces")environmentSetting(o,"hydrology","interfaces",float(integer(1,12)));
        else if(key=="--reflections"||key=="--no-reflections")
            environmentSetting(o,"hydrology","reflect",key=="--reflections"?1.f:0.f,true);
        else if(key=="--fog"||key=="--snow"||key=="--wind")environmentSetting(o,"weather",key.c_str()+2,float(number(0,4)));
        else if(key=="--visibility")environmentSetting(o,"weather","visibility",float(number(60,5000)));
        else if(key=="--cloud-base")environmentSetting(o,"weather","cloudBase",float(number(60,1500)));
        else if(key=="--air-steps")environmentSetting(o,"weather","steps",float(integer(3,48)));
        else if(key=="--daylight")environmentSetting(o,"weather","daylight",float(number(.05,1.5)));
        else if(key=="--interval")environmentSetting(o,"weather","interval",float(number(60,3600)));
        else if(key=="--traffic"||key=="--beacons"||key=="--tracking"||key=="--vegetation")
            environmentSetting(o,"weather",key.c_str()+2,1,true);
        else if(key=="--no-traffic"||key=="--no-beacons"||key=="--no-tracking"||key=="--no-vegetation")
            environmentSetting(o,"weather",key.c_str()+5,0,true);
        else if(key=="--backend"||key=="--device")o.device=value();
        else if(key=="--output")o.output=paths::asPath(value());
        else if(key=="--overwrite")o.overwrite=true;
        else if(key=="--width")o.width=integer(64,8192);
        else if(key=="--height")o.height=integer(64,8192);
        else if(key=="--columns"||key=="--cols")o.cols=integer(8,1024);
        else if(key=="--rows")o.rows=integer(4,512);
        else if(key=="--glyph-width")o.glyphW=integer(5,64);
        else if(key=="--glyph-height")o.glyphH=integer(9,112);
        else if(key=="--fps"){o.fps=integer(1,144);o.explicitFps=true;}
        else if(key=="--frames")o.frames=integer(1,100000);
        else if(key=="--capture-frame")o.captureFrame=integer(1,100000);
        else if(key=="--threads")o.threads=integer(1,24);
        else if(key=="--time")o.time=number(0,1e8);
        else if(key=="--duration")o.duration=number(.01,3600);
        else if(key=="--aspect")o.aspect=float(number(.5,4));
        else if(key=="--fov")o.fov=float(number(5,155));
        else if(key=="--ortho")o.ortho=float(number(.01,1.e5));
        else if(key=="--hidden")o.hidden=true;
        else if(key=="--fullscreen")o.fullscreen=true;
        else if(key=="--windowed")o.fullscreen=false;
        else if(key=="--monitor")o.monitor=integer(0,32);
        else if(key=="--single-frame")o.single=true;
        else if(key=="--paused")o.paused=true;
        else if(key=="--hud")o.hud=true;
        else if(key=="--no-tour")o.tour=false;
        else if(key=="--loop")o.loop=true;
        else if(key=="--mono"||key=="--no-color")o.colors=Colors::Mono;
        else if(key=="--color"){
            auto c=value();if(c=="16")o.colors=Colors::Basic;else if(c=="256")o.colors=Colors::Indexed;
            else if(c=="truecolor")o.colors=Colors::True;else if(c=="mono")o.colors=Colors::Mono;
            else if(c!="auto")throw std::runtime_error("Unknown color mode");
        }
        else if(key=="--ramp")o.ramp=value();
        else if(key=="--exposure")map.exposure=float(number(.001,100));
        else if(key=="--contrast")map.contrast=float(number(.25,3));
        else if(key=="--edges")map.edges=float(number(0,2));
        else if(key=="--bloom")map.bloom=float(number(0,1));
        else if(key=="--palette"){
            auto c=value();
            if(c=="steel")map.palette=Palette::Steel;else if(c=="amber")map.palette=Palette::Amber;
            else if(c=="physical")map.palette=Palette::Physical;else if(c=="silver")map.palette=Palette::Silver;
            else throw std::runtime_error("Unknown palette "+c);
        }
        else if(key=="--mapper"){
            auto c=value();
            if(c=="shape")map.mapping=Mapping::Shape;else if(c=="edges")map.mapping=Mapping::Edges;
            else if(c=="density")map.mapping=Mapping::Density;else throw std::runtime_error("Unknown mapper "+c);
        }
        else if(key=="--integrator"){
            auto c=value();
            if(c=="direct")cfg.integrator=Integrator::Direct;else if(c=="reflection")cfg.integrator=Integrator::Reflection;
            else if(c=="path")cfg.integrator=Integrator::Path;else throw std::runtime_error("Unknown integrator "+c);
        }
        else if(key=="--samples")cfg.samples=integer(1,12);
        else if(key=="--spp")cfg.spp=integer(1,256);
        else if(key=="--bounces")cfg.bounces=integer(1,12);
        else if(key=="--local-lights")cfg.localLights=integer(0,8);
        else if(key=="--seed"){cfg.seed=U(integer(0,2147483647));o.generator.seed=cfg.seed;}
        else if(key=="--ao")cfg.ao=float(number(0,5000));
        else if(key=="--temporal")cfg.temporal=float(number(0,.96));
        else if(key=="--error")cfg.stopError=float(number(0,1));
        else if(key=="--lod")cfg.lod=float(number(.1,16));
        else if(key=="--full-lod")cfg.fullLod=true;
        else if(key=="--no-shadows")cfg.shadows=false;
        else if(key=="--fixed-noise")cfg.fixedNoise=true;
        else if(key=="--vary-noise")cfg.fixedNoise=false;
        else if(key=="--no-reprojection")cfg.reprojection=false;
        else if(key=="--validation")o.validation=true;
        else if(key=="--cold")o.cold=true;
        else if(key=="--diagnostics")o.diagnostics=true;
        else throw std::runtime_error("Unknown argument "+key);
    }
    if(o.preset=="performance"||o.preset=="quality")o.preset.clear();
    if(o.command=="desktop"||o.command=="preview"||o.command=="wallpaper"||o.command=="render"||o.command=="export"||o.command=="benchmark")automaticPitch(o,o.width,o.height);
    if(o.quiet){
        if(!o.explicitFps&&(o.command=="desktop"||o.command=="terminal"))o.fps=18;
        o.hud=false;o.adaptive=true;
    }
    if(o.minSamples!=1&&o.minSamples!=2&&o.minSamples!=4&&o.minSamples!=6&&o.minSamples!=12)throw std::runtime_error("Invalid minimum samples");
    if(o.captureFrame&&(o.command!="desktop"||o.frames<o.captureFrame||o.output.empty()))
        throw std::runtime_error("--capture-frame needs desktop --output FILE and a frame number between 1 and --frames");
    if(o.testSwitches&&(!o.hidden||o.command!="desktop"||o.frames<2+o.testSwitches*2||o.inspectorTest))
        throw std::runtime_error("Library checks need desktop --hidden with two frames per scene");
    if(o.inspectorTest&&(!o.hidden||o.command!="desktop"||o.frames<12))
        throw std::runtime_error("Inspector checks need desktop --hidden --frames 12 or more");
    if(!o.testExportDir.empty()&&(!o.inspectorTest||!fs::is_directory(o.testExportDir)||o.frames<16||o.inspectorPage==6))
        throw std::runtime_error("Native export checks need a scratch directory, --test-inspector and at least 16 frames");
    if(!o.uiSnapshot.empty()){
        if(o.command!="desktop"||o.frames<1)throw std::runtime_error("Inspector snapshots need desktop --frames N");
        if(fs::exists(o.uiSnapshot)&&!o.overwrite)throw std::runtime_error("Output exists: "+paths::utf8(o.uiSnapshot));
        o.editor=true;
    }
    if(o.hidden&&o.command=="desktop"&&!o.frames)throw std::runtime_error("Hidden desktop tests need --frames N");
    if(o.command=="render"&&o.output.empty())throw std::runtime_error("Set an output file with --output");
    o.settings.validate();
    if(o.command!="help"&&o.resources.empty())throw std::runtime_error("Missing assets/fonts next to executable");
    return o;
}
Scene buildScene(const Options& o,std::stop_token stop){
    auto scene=compileProject(o.project,o.generator,stop);
    if(o.stars)scene.stars=*o.stars;
    if(o.motion)scene.speed=*o.motion;
    if(o.sun){
        if(len2(*o.sun)<1.e-10f)throw std::runtime_error("Sun direction must be nonzero");
        auto it=std::find_if(scene.lights.begin(),scene.lights.end(),[](auto& l){return l.kind==LightKind::Sun;});
        if(it==scene.lights.end())throw std::runtime_error("No directional light in this scene");
        it->direction=-unit(*o.sun);
    }
    (void)scene.path(o.preset);
    return scene;
}
std::unique_ptr<Renderer> backend(const Scene& s,const Options& o){
#ifdef ASTRA_GPU
    if(o.device=="auto"||o.device=="gpu"||o.device=="vulkan"){
        try{return vulkan(s,{o.resources/"shaders",o.validation,o.adapter,3,o.nativeWindow,o.cold});}
        catch(const std::exception& e){
            if(o.device!="auto"||o.validation||o.nativeWindow)throw;
            std::cerr<<"Vulkan unavailable ("<<e.what()<<"). Using CPU BVH.\n";
        }
    }
#endif
    if(o.device!="cpu"&&o.device!="auto")throw std::runtime_error("Backend not in build: "+o.device);
    return cpu(s,o.threads);
}
void Session::submit(const View& v,const Atlas& a,const Settings& q,double time,float phase,bool diag,float period){
    bool reset=cut||last.cols!=v.cols||last.rows!=v.rows||dot(last.forward,v.forward)<.84f||std::abs(last.halfY-v.halfY)>.01f;
    auto tick=Clock::now();pose.evaluate(data,v,time,phase,reset,q.lod,q.fullLod,period>0?period:loopSeconds,true);poseMs=ms(tick);
    renderer->submit(pose,{v,reset?v:last,q,index,reset,diag},a);
    last=v;cut=false;++index;
}
Output Session::frame(const View& v,const Atlas& a,const Settings& q,double time,float phase,bool diag){
    submit(v,a,q,time,phase,diag);auto out=renderer->take();out.stats.poseMs=poseMs;return out;
}
Navigation::Navigation(const Scene& s,const Options& o):time(o.time),travel(o.time){
    auto& path=s.path(o.preset);float u=phase(s,o);
    camera=path.sample(u<0?travel/path.seconds:phaseFor(path,u));speed=std::clamp(length(camera.target-camera.eye)*.18f,.8f,350.f);
    if(o.eye)camera.eye=*o.eye;
    if(o.target)camera.target=*o.target;
    if(o.up)camera.up=*o.up;
    manual=o.eye.has_value()||o.target.has_value()||o.up.has_value();
    if(o.fov)camera.fov=o.fov;
    if(o.ortho)camera.ortho=o.ortho;
}
float Navigation::phase(const Scene& s,const Options& o)const{
    auto& path=s.path(o.preset);
    // A live winter watch honors the actual interval between overflights.
    // File loops still close on the chosen duration, as does Meridian's orbit.
    if(!o.loop&&(path.id!="wallpaper"||s.climate.enabled||s.hydrology.enabled))return -1;
    double clock=time/(o.duration>0?o.duration:path.seconds);return float(clock-std::floor(clock));
}
void Navigation::update(const Scene& s,const Options& o,double dt){
    if(!o.paused)time+=dt;
    if(!manual&&o.tour){
        if(!o.paused)travel+=dt;
        auto& p=s.path(o.preset);float u=phase(s,o);
        camera=p.sample(u<0?travel/p.seconds:phaseFor(p,u));
        if(o.fov)camera.fov=o.fov;
        if(o.ortho)camera.ortho=o.ortho;
    }
}
void Navigation::steer(float yaw,float pitch,V step){
    View v(camera,4,4,1);manual=true;
    M spin=rotate(v.up,-yaw)*rotate(v.right,pitch);
    float distance=length(camera.target-camera.eye);
    camera.eye+=v.forward*step.z+v.right*step.x+v.up*step.y;
    camera.target=camera.eye+spin.vec(v.forward)*distance;camera.up=spin.vec(v.up);
}
}
