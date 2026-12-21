#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace astra {
// Bounded parallel_for. Call only from its owner. The calling thread also drains work.
class Jobs {
    std::vector<std::thread> workers;
    std::mutex m;
    std::condition_variable run,completed;
    std::function<void(int)> work;
    std::atomic<int> next{0};
    std::exception_ptr failed;
    int end=0,active=0;
    unsigned epoch=0;
    bool stop=false;
    void drain(){
        try{
            for(int i=next.fetch_add(1);i<end;i=next.fetch_add(1))work(i);
        }catch(...){
            std::lock_guard lock(m);next=end;if(!failed)failed=std::current_exception();
        }
    }
    void loop(){
        std::unique_lock lock(m);unsigned mine=0;
        for(;;){
            run.wait(lock,[&]{return stop||mine!=epoch;});
            if(stop)return;
            mine=epoch;lock.unlock();drain();lock.lock();
            if(--active==0)completed.notify_one();
        }
    }
    void shutdown(){
        {std::lock_guard lock(m);stop=true;}
        run.notify_all();for(auto& t:workers)if(t.joinable())t.join();
    }
public:
    explicit Jobs(int total=0){
        if(!total)total=std::clamp(int(std::thread::hardware_concurrency())-2,1,6);
        try{for(int i=1;i<std::clamp(total,1,24);++i)workers.emplace_back([this]{loop();});}
        catch(...){shutdown();throw;}
    }
    Jobs(const Jobs&)=delete;
    ~Jobs(){shutdown();}
    int threads()const{return int(workers.size())+1;}
    template<class F>void parallel(int count,F&& fn){
        if(count<2||workers.empty()){for(int i=0;i<count;++i)fn(i);return;}
        std::unique_lock lock(m);
        work=std::forward<F>(fn);failed=nullptr;next=0;end=count;active=int(workers.size());++epoch;
        lock.unlock();run.notify_all();drain();lock.lock();
        completed.wait(lock,[&]{return active==0;});work={};
        if(failed)std::rethrow_exception(failed);
    }
};
}
