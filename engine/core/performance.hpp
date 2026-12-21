#pragma once
#include "engine/render/render.hpp"
#include <deque>
namespace astra {
struct Resources {
    std::string cpu;
    std::uint64_t ram=0,available=0,working=0,peak=0;
};
Resources resources();
void requireHostMemory(std::uint64_t extra,const char* stage);
struct Timing {
    double average=0,median=0,p95=0,maximum=0;
};
Timing summarize(std::vector<double> values);
struct Meter {
    std::deque<double> samples;
    double total=0;
    // Take the quantiles from the same rolling window as the mean.
    // The cost of sorting is paid only when an inspector requests it.
    Timing snapshot() const {return summarize({samples.begin(),samples.end()});}
    void push(double t){
        samples.push_back(t);total+=t;
        if(samples.size()>180){total-=samples.front();samples.pop_front();}
    }
    double avg()const{return samples.empty()?0:total/samples.size();}
    double fps()const{return 1000./std::max(.00001,avg());}
};
// A controller never increases work above the selected quality. Downshifts
// need persistent overload. Recovery is deliberately slower than retreat.
class Governor {
    int level=0,over=0,under=0,hold=0;
    double mean=0,recovery=.62;
public:
    int tier() const {return level;}
    void reset(int tier=0){level=std::clamp(tier,0,5);over=under=hold=0;mean=0;recovery=.62;}
    // Select the frame budget and the headroom needed for the next promotion.
    Settings effective(const Settings& base,int minimum,bool optical=false);
    bool update(double cost,double target);
    double interval(double fps)const{return (level>4?1.5:1.)/fps;}
};
}
