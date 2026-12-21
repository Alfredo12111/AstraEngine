#pragma once
#include "engine/scene/world.hpp"
#include <span>
namespace astra {
// All dimensions are full lengths in metres, except explicit radii.
// Primitives are indexed, sharp corners split normals, and open spans are intentional.
class Builder {
    Mesh mesh;
    U vertex(V p,V n,float u=0,float v=0);
    void face(U a,U b,U c,U material);
public:
    explicit Builder(std::string name){mesh.name=std::move(name);}
    Mesh take(){return std::move(mesh);}
    Size count()const{return mesh.triangles.size();}
    void append(const Mesh&,M transform={},U overrideMat=none);
    void tri(V a,V b,V c,U mat);
    void quad(V a,V b,V c,V d,U mat);
    void box(V center,V dims,U mat,M orient={});
    void beam(V a,V b,float width,float depth,U mat,V up={0,0,1});
    void cone(V a,V b,float r0,float r1,U mat,int segments=12,bool caps=true);
    void tube(V a,V b,float radius,U mat,int segments=12,bool caps=true){cone(a,b,radius,radius,mat,segments,caps);}
    void ball(V p,float radius,U mat,int segments=20,int stacks=12);
    void arc(float inner,float outer,float z0,float z1,float begin,float end,U mat,int divisions,M transform={},bool caps=true);
    void torus(float major,float minor,U mat,int segments=64,int sides=8,M transform={},float begin=0,float end=tau);
    void sweep(std::span<const V> path,float radius,U mat,int sides=8,bool caps=true);
    void hex(V center,float radius,float wall,float height,U mat,M transform={});
};
}
