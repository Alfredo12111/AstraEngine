#pragma once
#include "editor.hpp"
#include <future>

namespace astra {
// Exactly one generation task at a time, with cooperative cancellation.
// Vulkan is initialized on this worker while the event loop stays available.
// Do not call a second loader concurrently because the Volk dispatch is global.
class Loading {
    std::future<std::unique_ptr<Studio>> result;
    std::jthread worker;
    std::atomic_int stage{0};
public:
    explicit Loading(Options opt,std::shared_ptr<const Visit> visit={}){
        std::promise<std::unique_ptr<Studio>> promise;result=promise.get_future();
        worker=std::jthread([this,visit=std::move(visit),options=std::move(opt),out=std::move(promise)](std::stop_token stop)mutable{
            try{
                if(visit)options.preset.clear();
                auto s=std::make_shared<Scene>(buildScene(options,stop));
                if(stop.stop_requested())throw std::runtime_error("Build cancelled");
                auto live=std::make_unique<Studio>(std::move(options),s);
                if(visit){
                    if(visit->state){
                        if(visit->state->objects.size()!=s->objects.size()||visit->state->groups.size()!=s->groups.size())
                            throw std::runtime_error("The scene changed while away. Reopen its project file.");
                        visit->state->restore(*s);s->validate();
                    }
                    live->options.preset=visit->options.preset;live->camera=visit->camera;
                }
                stage=1;
                if(!live->options.nativeWindow&&live->options.device=="cpu")stage=2;
                live->session=std::make_unique<Session>(*s,live->options);
                live->timing.device=live->session->renderer->name();
                if(stop.stop_requested())throw std::runtime_error("Build cancelled");
                out.set_value(std::move(live));
            }catch(...){out.set_exception(std::current_exception());}
        });
    }
    ~Loading(){worker.request_stop();if(worker.joinable())worker.join();}
    bool available()const{return result.wait_for(std::chrono::milliseconds(0))==std::future_status::ready;}
    std::string message()const{
        switch(stage.load()){
        case 0:return "Preparing geometry";
        case 2:return "Building CPU acceleration";
        default:return "Preparing render pipelines";
        }
    }
    void cancel(){worker.request_stop();}
    std::unique_ptr<Studio> take(){return result.get();}
};
}
