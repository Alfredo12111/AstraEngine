#pragma once
#include "apps/library.hpp"
#include "apps/export.hpp"
#include "engine/core/performance.hpp"

struct GLFWwindow;
namespace astra {
struct LiveStats {
    Statistics frame;
    Meter render,presentation,interval;
    std::string device;
    int columns=0,rows=0,tier=0;
};
struct Studio {
    Options options;
    std::shared_ptr<Scene> world;
    State initial;
    Navigation camera;
    LiveStats timing;
    std::optional<Options> replacement;
    std::unique_ptr<Session> session;
    std::unique_ptr<Export> movie;
    std::string note,visit,returnTo;
    bool dirty=true,cut=true,fontChanged=false,materialChanged=false;
    bool full=false,still=false,video=false,movieLoop=true;
    int movieSeconds=30;
    fs::path stillPath,moviePath;
    Studio(Options opt,std::shared_ptr<Scene> s):options(std::move(opt)),world(std::move(s)),initial(*world),camera(*world,options){
        if(options.sun)initial.lights=compileProject(options.project,options.generator).lights;
    }
    void changed(bool reset=true){dirty=true;cut|=reset;}
    void jump(const std::string& id){
        changeView(options,*session,camera,id);changed();
    }
};
class Inspector {
    struct Impl;std::unique_ptr<Impl> data;
public:
    Inspector(const Options&,GLFWwindow* view);
    ~Inspector();
    bool visible()const;
    void select(const Scene&,U object);
    void attach(Studio&);
    void exercise(Studio&,int step);
    void library();
    void toggle();
    void draw(Studio*,const std::string& task,const fs::path& snapshot={});
    bool cancelled();
};
}
