#include "app.hpp"
#include "engine/scene/json_tools.hpp"

namespace astra {
using namespace format;
namespace {
constexpr std::array<const char*,4> palettes{"silver","amber","steel","physical"};
constexpr std::array<const char*,3> modes{"density","edges","shape"};
constexpr std::array<const char*,3> integrators{"direct","reflection","path"};
template<class T,Size n>T choice(const J& v,const char* key,const std::array<const char*,n>& names,T initial){
    auto name=string(v,key,names[Size(initial)],"/render");
    for(Size i=0;i<n;++i)if(names[i]==name)return T(i);
    throw std::runtime_error(std::string("/render/")+key+": unknown value "+name);
}
void settings(Options& o,const J& v){
    auto where=std::string("/render");
    keys(v,where,{"quality","font","glyphWidth","glyphHeight","ramp","aspect","width","height","fps","palette","mapper","integrator",
        "samples","spp","bounces","localLights","ao","shadows","sunScale","skyScale","lod","fullLod","temporal","error","seed",
        "exposure","contrast","edges","bloom","stability","fov","ortho","adaptive","targetMs","minSamples","tour","loop","duration","time",
        "codec","crf","loopHistory","quiet","wallpaperMode","dense","tight","backend","reprojection","fixedNoise","whiteInk"});
    if(v.contains("quality"))quality(o,string(v,"quality",o.quality,where));
    auto integerField=[&](const char* key,int& out,int lo,int hi){out=integer(v,key,out,where,lo,hi);};
    auto realField=[&](const char* key,float& out,float lo,float hi){out=num(v,key,out,where,lo,hi);};
    auto flag=[&](const char* key,bool& out){out=boolean(v,key,out,where);};
    auto& q=o.settings;auto& a=q.ascii;
    o.weight=string(v,"font",o.weight,where);o.ramp=string(v,"ramp",o.ramp,where);
    require(o.weight=="Regular"||o.weight=="Medium"||o.weight=="Bold"||o.weight=="ExtraBold",where+"/font","expected packaged JetBrains Mono weight");
    integerField("width",o.width,64,8192);integerField("height",o.height,64,8192);
    if(v.contains("fps"))o.explicitFps=true;
    if(v.contains("glyphWidth")||v.contains("glyphHeight"))o.customPitch=true;
    integerField("glyphWidth",o.glyphW,5,64);integerField("glyphHeight",o.glyphH,9,112);integerField("fps",o.fps,1,144);
    integerField("samples",q.samples,1,12);integerField("spp",q.spp,1,256);integerField("bounces",q.bounces,1,12);
    integerField("localLights",q.localLights,0,8);q.seed=U(integer(v,"seed",int(q.seed),where,0,2147483647));
    realField("aspect",o.aspect,0,4);realField("fov",o.fov,0,155);realField("ortho",o.ortho,0,1.e5f);
    require(o.aspect==0||o.aspect>=.5f,where+"/aspect","expected 0 (automatic) or at least 0.5");
    require(o.fov==0||o.fov>=5,where+"/fov","expected 0 (automatic) or at least 5 degrees");
    realField("ao",q.ao,0,5000);realField("skyScale",q.skyScale,0,30);realField("sunScale",q.sunScale,0,30);
    realField("lod",q.lod,.1f,16);realField("temporal",q.temporal,0,.96f);realField("error",q.stopError,0,1);
    realField("exposure",a.exposure,.001f,100);realField("contrast",a.contrast,.25f,3);realField("edges",a.edges,0,2);
    realField("bloom",a.bloom,0,1);realField("stability",a.stability,0,1);
    flag("reprojection",q.reprojection);flag("fixedNoise",q.fixedNoise);flag("whiteInk",a.uniformInk);
    flag("shadows",q.shadows);flag("fullLod",q.fullLod);flag("adaptive",o.adaptive);flag("tour",o.tour);flag("loop",o.loop);flag("quiet",o.quiet);flag("wallpaperMode",o.wallpaperMode);flag("dense",o.dense);flag("tight",o.tight);
    realField("targetMs",o.targetMs,0,200);integerField("minSamples",o.minSamples,1,12);
    a.palette=choice(v,"palette",palettes,a.palette);a.mapping=choice(v,"mapper",modes,a.mapping);
    q.integrator=choice(v,"integrator",integrators,q.integrator);
    o.duration=num(v,"duration",float(o.duration),where,0,3600);o.time=num(v,"time",float(o.time),where,0,1.e8f);
    o.codec=string(v,"codec",o.codec,where);integerField("crf",o.crf,0,51);integerField("loopHistory",o.loopHistory,0,64);
    o.device=string(v,"backend",o.device,where);
    require(o.device=="auto"||o.device=="vulkan"||o.device=="gpu"||o.device=="cpu",where+"/backend","unsupported device");
    require(o.codec=="h264"||o.codec=="win-h264"||o.codec=="h264-444"||o.codec=="rgb"||o.codec=="lossless"||o.codec=="vp9",where+"/codec","unsupported codec");
    require(q.samples==1||q.samples==2||q.samples==4||q.samples==6||q.samples==12,where+"/samples","expected 1, 2, 4, 6 or 12");
    require(o.minSamples==1||o.minSamples==2||o.minSamples==4||o.minSamples==6||o.minSamples==12,where+"/minSamples","expected 1, 2, 4, 6 or 12");
    require(o.ramp.empty()||(std::all_of(o.ramp.begin(),o.ramp.end(),[](unsigned char c){return c>=32&&c<=126;})&&o.ramp.find_first_not_of(' ')!=std::string::npos),where+"/ramp","expected printable ASCII");
    q.validate();
}
}
void environmentSetting(Options& o,const char* medium,const char* field,float value,bool toggle){
    if(o.project.source.empty())throw std::runtime_error(std::string("Choose a scene with ")+medium+" first");
    auto j=parse(o.project.source,o.scene);
    auto& env=j["environment"];
    if(!env.contains(medium))throw std::runtime_error(std::string("This scene has no ")+medium);
    auto& entry=env[medium][field];
    if(toggle)entry=value>0;
    else if(std::string_view(field)=="steps"||std::string_view(field)=="interfaces")entry=int(value);
    else entry=value;
    o.project.source=j.dump();
}
void selectScene(Options& o,const std::string& name){
    if(name=="cavern"){selectScene(o,"crystal-cavern");return;}
    o.scene=name;o.project={};o.preset.clear();o.generator={};
    if(name=="orbital-megastructure"||name=="orbital"||name=="meridian")return;
    if(name=="studio"||name=="mirror"){o.project.base=name;return;}
    auto path=asPath(name);
    if(!fs::is_regular_file(path)){
        auto candidate=o.resources/"scenes"/asPath(name+".json");
        if(!fs::is_regular_file(candidate))throw std::runtime_error("Unknown scene: "+name);
        path=candidate;
    }
    if(path.extension()==".json"){
        o.project=readProject(path,o.generator);
        auto data=parse(o.project.source,name);
        if(data.contains("render"))settings(o,data.at("render"));
        o.preset=string(data,"preset","","");
    }else{
        o.project.base="empty";o.project.origin=fs::absolute(path);
        J scene={
            {"format","astra.scene"},{"version",1},{"base","empty"},{"name",utf8(path.stem())},
            {"assets",J::array({J{{"id","model"},{"file",utf8(path.filename())}}})},
            {"instances",J::array({J{{"id","primary"},{"asset","model"}}})},
            {"lights",J::array({J{{"id","key"},{"type","sun"},{"power",vector(V(5))},{"direction",vector({.75f,-.74f,-.68f})}}})},
            {"environment",J{{"sky",vector(V(.13f))}}}
        };
        o.project.source=scene.dump();
    }
}
void loadOptions(Options& o,const std::string& requested){
    J data=J::object();auto name=requested;
    if(!o.config.empty()){
        data=parse(load(o.config,1<<20),utf8(o.config));
        keys(data,"",{"format","version","scene","render","preset"});
        require(string(data,"format","","",true)=="astra.settings","/format","expected astra.settings");
        require(integer(data,"version",0,"",1,1)==1,"/version","expected version 1");
        if(name.empty()){
            name=string(data,"scene","","");
            if(!name.empty()&&asPath(name).has_extension())name=utf8((fs::absolute(o.config).parent_path()/asPath(name)).lexically_normal());
        }
    }
    selectScene(o,name.empty()?"orbital-megastructure":name);
    if(data.contains("render"))settings(o,data.at("render"));
    o.preset=string(data,"preset",o.preset,"");
}
std::string renderSettings(const Options& o){
    auto& q=o.settings;auto& a=q.ascii;
    J v={{"quality",o.quality},{"font",o.weight},{"ramp",o.ramp},{"glyphWidth",o.glyphW},{"glyphHeight",o.glyphH},
         {"width",o.width},{"height",o.height},{"fps",o.fps},{"samples",q.samples},{"spp",q.spp},{"bounces",q.bounces},{"localLights",q.localLights},
         {"aspect",o.aspect},{"fov",o.fov},{"ortho",o.ortho},{"ao",q.ao},{"skyScale",q.skyScale},{"sunScale",q.sunScale},
         {"lod",q.lod},{"temporal",q.temporal},{"error",q.stopError},{"seed",q.seed},{"exposure",a.exposure},{"contrast",a.contrast},
         {"edges",a.edges},{"bloom",a.bloom},{"stability",a.stability},{"shadows",q.shadows},{"fullLod",q.fullLod},
         {"reprojection",q.reprojection},{"fixedNoise",q.fixedNoise},{"whiteInk",a.uniformInk},{"adaptive",o.adaptive},{"tour",o.tour},{"loop",o.loop},{"targetMs",o.targetMs},{"minSamples",o.minSamples},
         {"palette",palettes[U(a.palette)]},{"mapper",modes[U(a.mapping)]},{"integrator",integrators[U(q.integrator)]},
         {"duration",o.duration},{"time",o.time},{"quiet",o.quiet},{"wallpaperMode",o.wallpaperMode},{"dense",o.dense},{"tight",o.tight},{"codec",o.codec},{"crf",o.crf},{"loopHistory",o.loopHistory}};
    return J{{"format","astra.settings"},{"version",1},{"render",v},{"preset",o.preset}}.dump(2);
}
}
