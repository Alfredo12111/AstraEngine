#pragma once
#include "engine/environment/hydrology.hpp"
#include "engine/environment/atmosphere.hpp"

namespace astra::optics {
using vec3=V;
using uint=U;
using exterior::field2;
using exterior::field3;
using exterior::randomFloat;
using exterior::smoothstep;
using std::min;
using std::max;
using std::abs;
using std::floor;
using std::sqrt;
using std::exp;
using std::pow;
using std::sin;
using std::cos;
inline V safeUnit(V x,V fallback){return unit(x,fallback);}
#define ASTRA_HOST
#define OPT_INLINE inline
#define OPT_READ(T) const T&
#define OPT_WRITE(T) T&
#include "engine/environment/waves.inl"
#include "engine/environment/mist.inl"
#include "engine/render/optics.inl"
#undef OPT_INLINE
#undef OPT_READ
#undef OPT_WRITE
#undef ASTRA_HOST
}
