#pragma once
#include "climate.hpp"
namespace astra::exterior {
using vec3=V;
using uint=U;
using std::min;
using std::max;
using std::floor;
using std::exp;
using std::abs;
using std::sin;
using std::cos;
inline float randomFloat(U v){return uniform(v);}
inline float smoothstep(float a,float b,float x){return smooth(a,b,x);}
#define ASTRA_HOST
#include "atmosphere.inl"
#undef ASTRA_HOST
inline V atmosphere(Air a,V origin,V dir,float depth,V lit,float cone,float sky){
    U rays=0;
    return atmosphere(a,origin,dir,depth,lit,cone,sky,0.f,rays,[](V,V,float){return true;});
}
}
