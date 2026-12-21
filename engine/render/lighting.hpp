#pragma once
#include "render.hpp"
namespace astra {
struct WeightedLight {Light light;float flux=1;};
struct LightSample {U index;float mass;};
struct LightNode {
    V center,half;
    float flux;
    U split,left,right,leaf;
    F4 slabLo{},slabHi{}; // four pairs of diagonal support planes
};
struct LightTable {
    std::vector<WeightedLight> entries;
    std::vector<LightNode> nodes;
    std::vector<U> byObject;
    U suns=0;
    void build(const Pose&);
    float branch(const LightNode&,V p)const;
    LightSample pick(V p,float u,U target=none)const;
};
struct Brdf {V value;float pdf;};
Brdf evaluateBrdf(V base,float metal,float rough,V n,V v,V l);
float stars(V direction,float density);
V stratification(int samples,int sample,float u,float v);
void expandPattern(std::array<float,12>& dst,const float* values,int count);
}
