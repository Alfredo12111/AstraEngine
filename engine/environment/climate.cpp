#include "climate.hpp"
namespace astra {
void Climate::validate() const{
    auto range=[](float x,float a,float b){return x>=a&&x<=b;};
    if(!range(fog,0,4)||!range(snow,0,4)||!range(wind,0,4)||!range(visibility,60,5000)||
       !range(daylight,.05f,1.5f)||!range(interval,60,3600)||!range(cloudBase,60,1500)||steps<3||steps>48)
        throw std::runtime_error("Invalid outdoor weather settings");
}
Air Air::sample(const Climate& c,double time,float phase,float period,float scale){
    if(!c.enabled)return {};
    period=std::clamp(period,.001f,86400.f);
    // Do not feed Unix timestamps to floating point noise fields. A bounded
    // periodic path also closes the advected part of a looping clip exactly.
    float u=phase>=0?fract(phase):float(std::remainder(time/1800.,1.));
    float t=phase>=0?period*u:float(std::remainder(time,1800.));
    float turn=tau*u;
    float distance=c.wind*(phase>=0?period:1800.f)/tau;
    float a=distance*std::sin(turn),b=distance*(1-std::cos(turn));
    V sun=unit(V{.64f,.09f+.42f*c.daylight,-.77f});
    return {{c.fog,c.snow,c.wind,c.visibility},
        {t,phase>=0?u:-1.f,period,float(c.steps)},
        {c.daylight,c.cloudBase,a+.26f*b,b-.26f*a},
        {sun,scale},{},{},{},{}};
}
Passage Passage::sample(const Climate& c,double time,float phase,float period){
    // Crossing is centred at t=36 in live playback. For a wallpaper, leave
    // stillness on both sides of the seam. Very short clips stay quiet.
    if(!c.traffic)return {0,false};
    double span=c.interval,mid=36;
    if(phase>=0){
        if(period<22)return {0,false};
        span=period/std::max(1.,std::round(double(period)/c.interval));
        mid=span*.6;time=fract(phase)*period;
    }
    double delta=std::remainder(time-mid,span);
    return {float(delta),std::abs(delta)<std::min(span*.38,33.)};
}
}
