#pragma once
#include "engine/geometry/surface.hpp"
namespace astra::exterior {
struct Fabric {
    U concrete,dark,joint,oxide,steel,enamel,snow,powder,glass;
    // Starts at local origin, length along X, outboard +Z, Y up.
    void fence(Builder&,float length,int bays,U seed,bool wreck,bool solid)const;
    void sign(Builder&,V base,float tilt,bool aged)const;
    void apron(Builder&,V centre,int n,int m,float size,U seed,bool wreck)const;
    void drift(Builder&,V centre,V radii,float angle,U seed)const;
};
}
