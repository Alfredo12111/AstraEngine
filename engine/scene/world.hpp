#pragma once
#include "engine/environment/climate.hpp"
#include "engine/environment/hydrology.hpp"
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <stop_token>
#include <unordered_map>

namespace astra {
struct Vertex {
    V p; float u=0; V n; float v=0; F4 t{};
};
struct Triangle { U a,b,c,material; };
static_assert(sizeof(Vertex)==48 && sizeof(Triangle)==16);
struct Mesh {
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    Aabb bounds;
    void finalize();
};
struct Material {
    std::string name;
    V albedo{.5f};float roughness=.45f;
    V emission{};float metal=0;
    float variation=0,transmission=0,ior=1.5f;
    Finish finish=Finish::Plain;
};
enum class LightKind:U {Sun,Point,Spot,Disk};
struct Light {
    std::string name;
    LightKind kind=LightKind::Sun;
    V power{1},position{0,0,0},direction{.4f,-.7f,-.6f};
    float radius=.0047f,inner=.9f,outer=.7f;
    U parent=0,emitter=none;
};
struct Keyframe {
    float phase=0;
    V translation{},rotation{},scaling{1.f};
};
struct Motion {
    V axis{0,0,1};
    float radiansPerSecond=0; // constant angular rate
    float sway=0,cycles=1,offset=0; // periodic swing
    V travel{};
    int loopTurns=0; // zero uses a periodic excursion
    float loopSwing=0;
    float duration=60;
    std::vector<Keyframe> track;
    Driver driver=Driver::Clock;
    M at(double time,float loop,float angularGain=1)const;
};
struct Group {
    std::string name; U parent=0; M local{}; Motion motion{}; std::string id{};
};
struct Object {
    std::string name;
    U group=0;
    U mesh=0,material=none;
    M local{};
    float tint=1;
    U mask=255;
    U medium=none,coarse=none;
    // Optional independent fine assemblies are entirely culled below minFootprint.
    float minFootprint=0;
    std::string id{};
    float pulse=0,pulseOffset=0;
    U pulseCycles=1;
    bool obstruction=false;
    // Visibility is independent of the ray classes this instance accepts.
    U hiddenMask=255;
    void setVisible(bool value){
        if(value==(mask!=0))return;
        if(value)mask=hiddenMask;
        else{hiddenMask=mask;mask=0;}
    }
};
struct Path {
    std::string id,title;
    std::vector<Camera> keys;
    float seconds=60;bool closed=true;
    std::vector<float> arc;
    void prepare();
    Camera sample(double phase)const;
};
struct Generator {
    int sectors=48,rings=4,lattice=2,detail=2;
    float scale=1,lights=1,speed=1;
    U seed=49152;
    float forest=1;
};
struct Scene {
    std::string name="untitled";
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Group> groups={{"World",0,{},{ },"world"}};
    std::vector<Object> objects;
    std::vector<Light> lights;
    std::vector<Path> paths;
    V sky{.015f,.018f,.024f};
    float stars=0;
    Climate climate;
    Hydrology hydrology;
    Waterways waterways;
    bool usesOptics()const;
    float metres=1;
    V terrain{};
    F4 stack;
    std::array<U,3> trails{none,none,none};
    U seed=1;
    float speed=1;
    void assignIds();
    U asset(Mesh mesh);
    U surface(Material material);
    U group(std::string name,U parent=0,M local={},Motion motion={});
    U place(U mesh,M local={},U parent=0,U material=none,std::string name={});
    const Path& path(const std::string& id)const;
    void validate()const;
    std::uint64_t triangleCount()const;
    std::uint64_t bytes()const;
private:
    Size assetBytes=0;
    std::unordered_map<std::uint64_t,std::vector<U>> interned;
};
struct Draw {
    M world{},inverse{},previous{};
    U mesh=none,material=none,mask=255,level=0;
    float tint=1;
    Aabb bounds;
};
struct Pose {
    Air air;
    WaterFrame water;
    std::vector<unsigned char> visible;
    std::vector<M> groups;
    std::vector<Draw> draws;
    // Dense list of active scene IDs, in stable scene order. This is the
    // page stream shared by the software and hardware top-level structures.
    std::vector<U> resident;
    U entered=0,evicted=0;
    std::vector<Light> lights;
    std::uint64_t represented=0;
    std::array<U,4> levels{};
    bool topologyChanged=true;
    // Consecutive, unlit instance spans. Only retained sessions may reuse a
    // page. They invalidate on every object edit and on any emitter rebind.
    struct Page {
        U first=0,end=0,start=0;
        std::array<U,4> levels{};
        std::uint64_t represented=0,revision=0;
        M basis;
        bool shown=false,settled=false;
        std::vector<U> active;
    };
    std::vector<Page> pages;
    View lastView;
    float lastBias=0;
    bool lastFull=false,retained=false;
    std::size_t reused=0;
    void evaluate(const Scene&,const View&,double seconds,float loopPhase=-1,bool reset=false,
                  float lodBias=1,bool full=false,float period=60,bool retainLayout=false);
};
Scene cavern(const Generator&,std::stop_token token={});
Scene observatory(const Generator&,std::stop_token token={});
Scene studio(bool mirror=false);
Scene orbital(const Generator&,std::stop_token token={});
}
