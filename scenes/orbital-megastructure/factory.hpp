#pragma once
#include "engine/geometry/builder.hpp"

namespace astra::meridian {
// Right-handed metres, +Y up, Z through the spindle. R and Z are deliberately
// independent. The rear decks do not share the plane of the stator spokes.
struct Deck { const char* name; float r,z,halfR,halfZ,gravity; int direction; };
constexpr Deck decks[]{
    {"Nacre",1100,-270,166,240,.34f,1},
    {"Argent",2240,-1070,266,365,.8f,-1},
    {"Lagrange",3490,90,240,328,1.f,1},
    {"Keel",4600,-1540,305,420,.92f,-1},
    {"Foundry",2840,-2770,178,220,.32f,1},
    {"Heliostat",6110,0,140,195,.05f,-1}
};
constexpr float shellRadius=1230;
constexpr float sleeveBase=1300,sleeveEnd=2980;
constexpr float railRadius=1090,railZ=3110;
constexpr int piers=7;
constexpr float pierAngle=.13f;
struct Module { U fine=none,medium=none,coarse=none; };
struct Finish {
    U ceramic,ivory,steel,titanium,dark,mirror,carbon,alloy,silicon,porcelain;
    U window,line,flare,guide;
};
struct Factory {
    const Generator& gen;
    std::stop_token token;
    Scene scene;
    Finish m{};
    U root=0;
    explicit Factory(const Generator& params,std::stop_token stop);
    void check() const { if(token.stop_requested())throw std::runtime_error("Generation cancelled"); }
    U store(Builder b){check();return scene.asset(b.take());}
    template<class Build> Module levels(const std::string& label,Build&& build){
        Module out;
        auto run=[&](int tier){
            Builder b(label+(tier==2?"":tier==1?" [middle]":" [distant]"));build(b,tier);
            return store(std::move(b));
        };
        out.fine=run(gen.detail);
        if(gen.detail>=2)out.medium=run(1);
        if(gen.detail>=1)out.coarse=run(0);
        return out;
    }
    U set(Module a,U group,M x={},float tone=1.f,float cutoff=0.f){
        U i=scene.place(a.fine,x,group);
        Object& item=scene.objects[i];item.tint=tone;item.medium=a.medium;item.coarse=a.coarse;item.minFootprint=cutoff;
        return i;
    }
    float noise(U index,U salt=0)const{return uniform(index*4369+gen.seed+salt*15731);}
    static Motion turning(float omega,float swing){
        Motion spin;spin.radiansPerSecond=omega;spin.loopSwing=swing;return spin;
    }
    void drive();
    void cage();
    void railway();
    void ring(const Deck& spec,int index);
    void bridges();
    void tours();
    void light();
};
inline void radial(Builder& b,float a,float r,float z,float dr,float length,float depth,U material){
    b.box(polar(a,r,z),{dr,length,depth},material,rz(a));
}
// A triangulated four-chord girder, size in metres. Local y is the across axis.
void girder(Builder&,V start,V end,float width,float depth,float beam,int spans,U paint,U shadow,int detail,V up={0,0,1});
}
