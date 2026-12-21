#pragma once
#include "engine/math/math.hpp"

namespace astra {
// The medium operates in metres. The scene generator owns the emitter
// locations, while these controls can change independently during playback.
struct Hydrology {
    bool enabled=false;
    float sparkle=1,transparency=1,flow=1,ripples=1,falls=1,caustics=1;
    float mist=1,visibility=2300,particles=1,biology=1;
    int steps=12,interfaces=5;
    bool reflect=true;
    void validate()const;
};
struct Waterways {
    F4 bounds{-1.e6f,1.e6f,-1.e6f,1.e6f}; // X range, Z range of the upper pool
    float level=0,lower=-1.e6f;
    std::array<F4,6> openings{}; // centre on the light axis, shaft radius
    std::array<F4,10> impacts{};  // plunge pool centre, spray radius
    std::array<F4,4> springs{};  // drip source and interval between drops
    void validate()const;
};
// Trajectories are shared by the sheet, foam, ripples and spray volume.
struct Spill {
    V source,velocity;
    float level;
    float flight()const;
    V position(float t)const{return source+velocity*t-V{0,4.905f*t*t,0};}
    V impact()const{return position(flight());}
};
// std430 extension of the existing parameter buffer. A zero step count
// disables the medium. Each oscillator is reduced in double precision
// before upload, including the turbulent high-frequency components.
struct alignas(16) WaterFrame {
    F4 optics;    // sparkle, transmission, ripple, caustic gain
    F4 vapour;    // mist, extinction distance, particle density, samples
    F4 budget;    // interfaces, reflected branch, biology, waterfall flux
    F4 bounds;    // upper reservoir extent
    F4 levels;    // surface, downstream level, scene scale, padding
    F4 swell,capillary,stream,drift;
    F4 openings[6],impacts[10];
    F4 springs[4],packets[4]; // source+period, pool+flight+impact age+radius
    bool active()const{return vapour.w>0.f;}
    static WaterFrame sample(const Hydrology&,const Waterways&,double time,float phase,float period,float scale);
};
static_assert(sizeof(WaterFrame)==528);
}
