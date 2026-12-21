#pragma once
#include "engine/geometry/geology.hpp"
#include "engine/geometry/mineral.hpp"

namespace astra::karst {
// Visibility channels distinguish an opaque shadow caster from a thin
// veil, a refracting water boundary and a stream of spray.
constexpr U solid=1,mineral=2,pool=4,spray=8,veil=16;
constexpr V up{0,1,0};
inline V around(float angle){return {std::cos(angle),0,std::sin(angle)};}
struct Levels {U high,medium=none,low=none;};
struct Formation {
    V foot,tip;
    float radius;
    geo::Habit habit;
    int tint=0;
    float spin=0;
};
struct Minerals {
    U shale,basalt,limestone,chalk,wet,silt,travertine,vein;
    U lake,river,rain,foam,jet,mist;
    U hypha,cap,lichen;
    U cleavage;
    std::array<U,6> glass;
    Minerals(Scene&);
};
struct Basin {
    Scene& s;
    const Generator& g;
    std::stop_token stop;
    Minerals m;
    U root,wall,reefs,roof,beds,dolines,delta,trenches,beach,crowns,grove,water,life;
    Levels clasts[12],speleothems[12],lattice[4][12];
    U colony[5]{};
    explicit Basin(Scene&,const Generator&,std::stop_token);
    void check()const;
    U add(U group,Mesh mesh,U mask=solid,M local={});
    U instance(U group,Levels,M local,U mask=solid,U mat=none,float minimum=0,float tint=1,std::string name={});
    U stone(U group,V centre,V radii,U seed,U material=none,float minimum=.42f);
    void pendant(U group,V base,V tip,float r,U seed,U material=none,float minimum=.48f);
    geo::HeightQuery support(U object)const{
        const auto& o=s.objects[object];
        return geo::HeightQuery(s.meshes[o.mesh],o.local);
    }
    U ledge(U group,V centre,V radii,U seed,U material,int density=1);
    void bridge(U group,V a,V b,float rise,float width,float depth,U seed);
    void crystal(U group,const Formation&,U seed,float minimum=0);
    void sprayOf(U group,const Formation&,int count,U seed,bool fallen=false);
    void deposits(U group,V centre,float radius,float height,int count,U seed,int tint=0);
    void habitat(V p,V normal,float span,U seed);
    void nursery(V p,const geo::HeightQuery& bank,U seed);
    void catalog();
    void shell();
    void cathedrals();
    void terraces();
    void gardens();
    void seep();
    void cataracts();
    void submerged();
    void cameras();
};
float bedHeight(float x,float z);
}
