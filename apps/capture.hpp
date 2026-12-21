#pragma once
#include "apps/app.hpp"
#include "engine/core/path.hpp"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace astra {
// K captures the clean cells *before* help text, palette changes or another
// library visit. One writer owns all compression. No renderer or UI object
// crosses to its thread, and a burst of key presses has a bounded footprint.
class LiveCaptures {
    struct Shot {
        Grid grid;
        Atlas atlas;
        Options settings;
        fs::path path,label;
        bool required;
    };
    struct Receipt {
        fs::path path;
        bool required;
        std::string error;
    };
    std::mutex gate;
    std::condition_variable changed;
    std::deque<Shot> waiting;
    std::deque<Receipt> receipts;
    std::size_t outstanding=0; // UI thread only
    bool closing=false;
    std::jthread writer;

    void consume(){
        for(;;){
            std::unique_lock lock(gate);
            changed.wait(lock,[this]{return closing||!waiting.empty();});
            if(waiting.empty())return;
            auto shot=std::move(waiting.front());
            waiting.pop_front();
            lock.unlock();
            changed.notify_one();
            Receipt done{std::move(shot.label),shot.required,{}};
            try{save(shot.grid,shot.atlas,shot.settings,shot.path);}
            catch(const std::exception& e){done.error=e.what();}
            catch(...){done.error="Unknown capture error";}
            lock.lock();
            receipts.push_back(std::move(done));
        }
    }
public:
    void submit(const Grid& grid,const Atlas& atlas,const Options& settings,
                int w,int h,const fs::path& file,bool required=false){
        // Copy only the output fields used by save(). A project may contain
        // megabytes of source text and a handle to the current window.
        Options snap;
        snap.width=w;snap.height=h;snap.weight=settings.weight;
        snap.metadata=settings.metadata;snap.colors=settings.colors;snap.overwrite=settings.overwrite;
        std::unique_lock lock(gate);
        if(closing)throw std::logic_error("Capture after shutdown");
        if(!writer.joinable())writer=std::jthread([this]{consume();});
        changed.wait(lock,[this]{return waiting.size()<2;});
        waiting.push_back({grid,atlas,std::move(snap),fs::absolute(file),file,required});
        ++outstanding;
        lock.unlock();
        changed.notify_one();
    }
    // The UI owns this poll, including after join. A later inspector action
    // takes precedence over a stale success notification.
    bool poll(std::string& status){
        if(!outstanding)return false;
        std::lock_guard lock(gate);
        bool update=false;
        while(!receipts.empty()){
            auto done=std::move(receipts.front());
            receipts.pop_front();--outstanding;
            if(!done.error.empty()){
                if(done.required)throw std::runtime_error(done.error);
                status="Capture failed: "+done.error;
                update=true;
            }else if(!done.required&&status=="Saving "+paths::utf8(done.path)){
                status="Saved "+paths::utf8(done.path);
                update=true;
            }
        }
        return update;
    }
    void finish(){
        if(!writer.joinable())return;
        {
            std::lock_guard lock(gate);
            closing=true;
        }
        changed.notify_one();
        writer.join();
    }
    ~LiveCaptures(){finish();}
};
}
