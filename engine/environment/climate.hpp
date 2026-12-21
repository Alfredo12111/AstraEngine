#pragma once
#include "engine/math/math.hpp"

namespace astra {
// Opt-in outdoor medium. All distances, including the fog extinction length,
// are in scene metres. Animation drivers depend on this state, never a scene ID.
enum class Finish : U { Plain, Enamel, Aluminium, Iron, Cement, Powder, Rime, Bark, Needles, Tarmac, Lens, Limestone, Glass, Snowfield,
    Strata, Flowstone, Crystal, Cleavage, Pool, Cascade, Froth, Microbe, Runoff };
enum class Driver : U { Clock, Tracking, Gust, Transit, Rotor };
struct Climate {
    bool enabled=false;
    float fog=1, snow=.8f, wind=1, visibility=620, daylight=.82f;
    bool tracking=true,traffic=true,beacons=true,vegetation=true;
    float interval=300;
    float cloudBase=284;
    int steps=10;
    void validate() const;
};
// Same std430 layout on both renderers. Absent outdoors costs zero march steps.
struct alignas(16) Air {
    F4 medium;    // extinction multiplier, snowfall, wind, visibility
    F4 clock;     // seconds, normalized loop or -1, period, step count or 0
    F4 weather;   // daylight, cloud base, wind displacement x/z
    F4 light;     // sun direction, world scale
    F4 terrain;   // elevation gain, field wavelength, flat radius, key strength
    F4 stack;     // steam source and extinction
    F4 travel;    // common axis of translational emitters
    F4 trail[3];  // origins and condensation weights
    bool active()const{return clock.w>0;}
    static Air sample(const Climate&,double time,float phase,float period,float scale);
};
static_assert(sizeof(Air)==160);
struct Passage {
    // Signed time in the local reference frame of a linear fly-by. The long
    // return leg is absent from the acceleration structure, including shadows.
    float seconds;
    bool visible;
    static Passage sample(const Climate&,double time,float phase,float period);
};
}
