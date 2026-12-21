#pragma once
#include "builder.hpp"

namespace astra::geo {
// Continuous fields in world space keep strata and joints aligned between
// adjoining formations. All functions are deterministic for signed coordinates.
float noise(V p,U seed=0);
float strata(V p);
float relief(V p,U seed=0);
// Scalar fields can be sampled concurrently in different rows.
using Field=std::function<float(V)>;
using Warp=std::function<V(V)>;
Mesh contour(std::string name,U material,Aabb bounds,float cell,const Field&,const Warp&,
             std::stop_token stop={});

// Smooth or lightly creased indexed sheets. Upstream supplies the true
// material coordinates, so velocity and distance can be interpolated too.
struct Sheet {
    Mesh mesh;
    explicit Sheet(std::string label){mesh.name=std::move(label);}
    U point(V p,float u=0,float v=0);
    void face(U a,U b,U c,U m);
    void quad(U a,U b,U c,U d,U m);
    void rows(U start,int columns,int spans,U material,bool wrap=false);
    Mesh take();
};
// Vertical support queries for grounded scree, stalactites and colonies.
// The build-time index uses projected triangle bounds. It never has to
// retain a pointer into the scene's growing mesh or instance arrays.
class HeightQuery {
    struct Patch {V origin,u,v;float det;};
    static constexpr int size=16;
    std::vector<Patch> patches;
    std::array<std::vector<U>,size*size> bins;
    V low,extent;
    int x(float value)const;
    int z(float value)const;
public:
    HeightQuery(const Mesh&,M transform);
    bool project(V& p,bool bottom=false)const;
};
struct Section {float height,radius,shiftX=0,shiftZ=0;};
// A sequence of radial sections, from the buried root to the weathered cap.
// Height and radius may have independent scales. Thickness changes across
// beds, while jointing carries through successive beds.
Mesh escarpment(std::string name,U material,std::span<const Section> profile,
                int sides,int intervals,U seed,float erosion,float fluting=0);
Mesh breccia(std::string name,U material,U seed,int sides,int rows);
}
