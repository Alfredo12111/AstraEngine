#include "hydrology.hpp"

namespace astra {
void Hydrology::validate()const{
    for(float v:{sparkle,transparency,flow,ripples,falls,caustics,mist,particles,biology})
        if(!std::isfinite(v)||v<0||v>3)throw std::runtime_error("Invalid hydrology gain");
    if(!std::isfinite(visibility)||visibility<20||visibility>20000||steps<3||steps>48||interfaces<1||interfaces>12)
        throw std::runtime_error("Invalid hydrology visibility or optical budget");
}
void Waterways::validate()const{
    if(!valid(bounds.xyz)||!std::isfinite(bounds.w)||bounds.xyz.x>=bounds.xyz.y||bounds.xyz.z>=bounds.w||
       !std::isfinite(level)||!std::isfinite(lower)||level<lower)throw std::runtime_error("Invalid catchment");
    auto check=[](F4 v){
        if(!valid(v.xyz)||!std::isfinite(v.w)||v.w<0||v.w>1.e5f)throw std::runtime_error("Invalid water source or light shaft");
    };
    for(auto v:openings)check(v);
    for(auto v:impacts)check(v);
    for(auto v:springs){
        check(v);
        if(v.w>0&&(v.w<.5f||v.xyz.y<=level||v.xyz.y>level+120))
            throw std::runtime_error("Invalid drip source");
    }
}
float Spill::flight()const{
    if(!valid(velocity)||!valid(source)||!std::isfinite(level)||level>source.y)
        throw std::runtime_error("Invalid waterfall trajectory");
    return (velocity.y+std::sqrt(sq(velocity.y)+19.62f*(source.y-level)))/9.81f;
}
WaterFrame WaterFrame::sample(const Hydrology& h,const Waterways& w,double time,float phase,float period,float scale){
    WaterFrame f;
    f.optics={h.sparkle,h.transparency,h.ripples,h.caustics};
    f.vapour={h.mist,h.visibility,h.particles,h.enabled?float(h.steps):0.f};
    f.budget={float(h.interfaces),h.reflect?1.f:0.f,h.biology,h.falls};
    f.levels={w.level,w.lower,scale,0};
    if(!h.enabled)return f;
    f.bounds=w.bounds;
    std::copy(w.openings.begin(),w.openings.end(),f.openings);
    std::copy(w.impacts.begin(),w.impacts.end(),f.impacts);
    auto angle=[&](double hz,double speed){
        double rate=hz*speed;
        constexpr double turn=6.2831853071795864769;
        if(phase<0)return float(std::remainder(time*rate,1.)*turn);
        if(rate==0)return 0.f;
        return float(std::remainder(double(fract(phase))*std::max(1.,std::round(period*rate)),1.)*turn);
    };
    f.swell={angle(.1031,h.flow),angle(.1594,h.flow),angle(.2317,h.flow),angle(.0719,h.flow)};
    f.capillary={angle(.3597,h.flow),angle(.4923,h.flow),angle(.6651,h.flow),angle(.8237,h.flow)};
    f.stream={angle(.287,h.flow),angle(.7331,h.flow),angle(1.193,h.flow),angle(.0613,h.flow)};
    // Store elapsed time since impact, shared by the airborne stream
    // and the waves it emitted. Nothing accumulates at frame rate.
    for(int i=0;i<4;++i){
        auto emitter=w.springs[i];
        if(emitter.w<=0)continue;
        float age=fract(angle(1./emitter.w,h.flow)/tau+uniform(i*919u))*emitter.w;
        f.springs[i]=emitter;
        f.packets[i]={w.level,Spill{emitter.xyz,{},w.level}.flight(),age,.016f+.011f*uniform(177u+i)};
    }
    f.drift={angle(.00472,1),angle(.00907,1),angle(.01613,1),angle(.02735,1)};
    return f;
}
}
