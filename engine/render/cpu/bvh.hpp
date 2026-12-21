#pragma once
#include "engine/scene/world.hpp"
#include "engine/core/jobs.hpp"
namespace astra {
struct Hit {
    float t=farClip;U id=none,face=none;float u=0,v=0;
    explicit operator bool()const{return id!=none;}
};
struct Surface {
    V p,n,faceN,albedo,emission;float metal=0,roughness=1,transmission=0,ior=1;
    U material=none;
};
struct BvhNode {Aabb box;U first=0,count=0;};
static_assert(sizeof(BvhNode)==32);
class Bvh {
    std::vector<BvhNode> nodes;
    std::vector<U> order;
#if !defined(ASTRA_SCALAR_BVH) && (defined(__SSE2__) || defined(_M_X64))
    // Two binary levels share a cache-aligned packet. Source indices
    // allow refitting without changing the binary tree used for proximity.
    struct alignas(64) Packet {
        float bounds[3][2][4]{};
        U source[4]{none,none,none,none},next[4]{};
        void update(const std::vector<BvhNode>&);
    };
    static constexpr U leafBit=1u<<31;
    std::vector<Packet> wide;
    U pack(U index);
    Size packetBytes()const{return wide.size()*sizeof(Packet);}
#else
    Size packetBytes()const{return 0;}
#endif
    void divide(const std::vector<Aabb>& boxes,U index,U first,U count,int depth,int leaf);
public:
    void build(const std::vector<Aabb>& boxes,int leaf=4);
    void remap(const std::vector<U>& ids){for(auto& index:order)index=ids.at(index);}
    void refit(const std::vector<Draw>& draws);
    template<class Visitor> void overlap(Aabb area,Visitor&& visit)const;
    template<class Visitor> bool visit(Ray ray,float& limit,Visitor&& test)const;
    Size bytes()const{return nodes.size()*sizeof(BvhNode)+order.size()*sizeof(U)+packetBytes();}
};
class CpuAccel {
    const Scene& scene;
    std::vector<Bvh> bottom;
    struct FaceData { V origin,u,v; };
    std::vector<std::vector<FaceData>> faces;
    Bvh top;
    U age=0;
    std::vector<U> resident;
    const Pose* pose=nullptr;
    template<bool any> bool trace(Ray ray,Hit& hit,float minT,U mask)const;
public:
    CpuAccel(const Scene&,Jobs&);
    void update(const Pose&);
    Hit closest(Ray ray,float limit=farClip,float minT=.0001f,U mask=255)const;
    bool occluded(Ray ray,float limit=farClip,float minT=.0001f,U mask=255)const;
    Hit proximity(V point,float limit,U mask=255)const;
    Surface surface(Ray ray,const Hit&)const;
    Size bytes()const;
};
}
