#include "engine/core/path.hpp"
#include "apps/library.hpp"
#include "apps/studio_link.hpp"
#include "benchmark.hpp"
#include "engine/animation/clearance.hpp"
#include "apps/export.hpp"
#include "engine/platform/output.hpp"
#ifdef ASTRA_GPU
#include "engine/render/vulkan/api.hpp"
#endif
#include <iostream>
#include <numeric>
#include <iomanip>
#include <csignal>
namespace astra {
int execute(Options o){
    if(o.command=="help"){help();return 0;}
    if(o.command=="replay")return replay(o);
    if(o.command=="describe")return describeScene(o);
    if(o.command=="preview")return preview(o);
    if(o.command=="library"){
        for(auto& item:catalogue(o.resources)){
            Options copy=o;Atlas atlas;
            auto grid=readGrid(item.thumbnail,copy,atlas);
            std::cout<<item.id<<" | "<<item.title<<" / "<<item.subtitle<<" | "<<item.entry<<" | "
                     <<grid.cols<<"x"<<grid.rows<<" ASCII preview | "<<item.seconds<<"s wallpaper\n";
        }
        return 0;
    }
    if(o.command=="views"){
        auto scene=buildScene(o);
        for(auto& view:scene.paths)std::cout<<view.id<<" | "<<view.title<<" | "
           <<(view.keys.size()>1?std::to_string(int(view.seconds))+"s":"fixed")<<"\n";
        return 0;
    }
    if(o.command=="terminal")return terminal(o);
#ifdef ASTRA_DESKTOP
    if(o.command=="desktop")return desktop(o);
#ifdef _WIN32
    if(o.command=="wallpaper")return wallpaper(o);
#endif
#endif
    if(o.command=="devices"){
        std::cout<<"CPU BVH available\n";
#ifdef ASTRA_GPU
        devices(std::cout,o.validation);
#endif
        return 0;
    }
    if(o.command!="render"&&o.command!="export"&&o.command!="benchmark"&&o.command!="validate")throw std::runtime_error("Unknown command "+o.command+" (try --help)");
    if(o.colors==Colors::Mono||o.output.extension()==".txt")o.settings.ascii.uniformInk=true;
    auto start=Clock::now();
    Atlas atlas;atlas.build(o.font(),o.glyphW,o.glyphH,o.ramp);
    int cols=o.cols?o.cols:o.width/o.glyphW,rows=o.rows?o.rows:o.height/o.glyphH;
    if(!o.aspect)o.aspect=float(o.glyphH)/o.glyphW;
    auto t=Clock::now();Scene scene=buildScene(o);double gen=ms(t);t=Clock::now();
    if(!o.saveScene.empty()){
        if(fs::exists(o.saveScene)&&!o.overwrite)throw std::runtime_error("Output exists: "+paths::utf8(o.saveScene));
        if(o.saveScene.has_parent_path())fs::create_directories(o.saveScene.parent_path());
        State initial(scene);
        if(o.sun)initial.lights=compileProject(o.project,o.generator).lights;
        publishText(o.saveScene,serializeProject(o.project,o.generator,scene,initial,o.saveScene,renderSettings(o)),o.overwrite);
    }
    Session session(scene,o);Navigation nav(scene,o);
    std::cerr<<session.renderer->name()<<" | "<<scene.name<<" | "<<cols<<"x"<<rows<<" | "<<scene.objects.size()<<" instances, "
             <<scene.triangleCount()<<" unique triangles | generation "<<gen<<" ms, startup "<<ms(t)<<" ms\n";
    if(o.command=="export")return exportVideo(o,session);
    if(o.command=="benchmark")return benchmark(o,session,atlas,gen,ms(t));
    auto tick=Clock::now();
    if(interrupted)return 130;
    bool diagnostic=o.command=="validate"||o.diagnostics;
    auto out=o.loop&&o.loopHistory&&o.command=="render"?loopStill(o,session,atlas,diagnostic):
        session.frame(View(nav.camera,cols,rows,o.aspect),atlas,o.settings,nav.time,nav.phase(scene,o),diagnostic);
    out.grid.verify();auto& s=out.stats;
    std::cerr<<std::fixed<<std::setprecision(2)<<"Frame "<<ms(tick)<<" ms | "<<s.rays<<" rays, "<<s.primary<<" primary, "<<s.secondary<<" secondary, "
             <<s.hits<<" hits, "<<s.triangles<<" instanced triangles | AS "<<s.asMs<<" ms, trace "<<s.lightingMs<<" ms, history "<<s.historyMs<<" ms, map "<<s.mappingMs<<" ms\n";
    if(o.command=="validate"){
        for(auto& c:clearances(scene,144,o.project.base=="orbital-megastructure"?.85f*o.generator.scale:o.project.base=="rt64"?.11f*o.generator.scale:.01f))
            std::cerr<<c.path<<" | sampled clearance >= "<<c.distance<<" metres\n";
        for(auto& a:out.features)if(!valid(a.radiance.xyz)||!valid(a.normal.xyz))throw std::runtime_error("Invalid radiance or normal");
        if(!s.hits)throw std::runtime_error("No visible geometry in default view");
        std::cout<<"PASS: all cells printable, finite camera samples\n";
    }
    if(o.command=="render"||!o.output.empty())save(out.grid,atlas,o,o.output);
    std::cerr<<"Total "<<ms(start)<<" ms\n";return 0;
}
}
static int entry(int argc,char** argv){
    std::signal(SIGINT,[](int){astra::interrupted=true;});
    try{
        if(argc>=4&&std::string_view(argv[1])=="--studio-id"){
            astra::shellipc::connect(argv[2]);
            argv[2]=argv[0];argv+=2;argc-=2;
        }
        auto result=astra::execute(astra::parse(argc,argv));
        astra::shellipc::event("exit",std::to_string(result));
        return result;
    }
    catch(const std::exception& e){astra::shellipc::event("error",e.what());std::cerr<<"ascii-render: "<<e.what()<<'\n';return 1;}
}
#if defined(_WIN32) && defined(_MSC_VER)
int wmain(int argc,wchar_t** args)try{
    std::vector<std::string> utf8;utf8.reserve(argc);
    std::vector<char*> values;values.reserve(argc+1);
    for(int i=0;i<argc;++i){
        // Keep separators unchanged. Arguments can also be custom glyph ramps.
        auto u=std::filesystem::path(args[i]).u8string();
        utf8.emplace_back(reinterpret_cast<const char*>(u.data()),u.size());
        values.push_back(utf8.back().data());
    }
    values.push_back(nullptr);
    return entry(argc,values.data());
}catch(const std::exception& e){std::cerr<<"ascii-render: "<<e.what()<<'\n';return 1;}
#else
int main(int argc,char** argv){return entry(argc,argv);}
#endif
