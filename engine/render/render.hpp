#pragma once
#include "engine/ascii/grid.hpp"
#include "engine/scene/world.hpp"
#include "engine/core/jobs.hpp"
#include <chrono>
#include <utility>
namespace astra {
using Clock=std::chrono::steady_clock;
inline double ms(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}

enum class Integrator:U {Direct,Reflection,Path};
struct Settings {
    MappingOptions ascii;
    Integrator integrator=Integrator::Reflection;
    int samples=6; // stratified positions per cell
    int spp=1; // paths per position
    int bounces=2;
    int localLights=1;
    float ao=0;
    float sunScale=1;
    float skyScale=1;
    float lod=1;
    float temporal=.68f;
    float stopError=0;
    U seed=42;
    bool shadows=true;
    bool fullLod=false;
    bool fixedNoise=false;
    bool debug=false;
    bool reprojection=true;
    void validate()const;
};
struct alignas(16) Feature {
    F4 radiance;               // HDR, subcell coverage
    F4 normal;                 // world normal, linear camera Z
    F4 albedo;                 // base color, roughness
    F4 emission;               // emissive color, metallic
    F4 motion;                 // previous projection x, y, z, effective history
    U4 tag;                    // instance+1, material+1, rays, primary samples
    std::array<float,12> pattern{}; // linear subcell luminance, 3 by 4
};
static_assert(sizeof(Feature)==144);
struct FrameInput {
    View view,previous;
    Settings settings;
    U number=0;
    bool reset=true;
    bool diagnostics=false;
};
struct Statistics {
    double shaderMs=0,readbackMs=0,poseMs=0;
    std::uint64_t secondary=0,gpuBudget=0,gpuTotal=0;
    U driver=0,queued=0;
    double deviceMs()const{return asMs+lightingMs+historyMs+mappingMs+readbackMs;}
    std::uint64_t cachedBytes=0,blasBytes=0,blasRawBytes=0;
    double prepareMs=0,asMs=0,lightingMs=0,historyMs=0,mappingMs=0,graphicsMs=0,latencyMs=0;
    std::uint64_t rays=0,primary=0,hits=0,paths=0,triangles=0,gpuBytes=0,accelBytes=0,geometryBytes=0;
    std::array<U,4> levels{};
    U instances=0,frame=0,resident=0,entered=0,evicted=0;
    void measure(const Pose& pose){
        instances=U(pose.draws.size());levels=pose.levels;triangles=pose.represented;
        resident=U(pose.resident.size());entered=pose.entered;evicted=pose.evicted;
    }
};
struct Output {
    Grid grid;
    std::vector<Feature> features;
    Statistics stats;
};
class Renderer {
public:
    virtual ~Renderer()=default;
    virtual std::string name()const=0;
    virtual void updateMaterials(){} // CPU reads the live scene directly
    virtual bool present(const Grid&,const Atlas&,int,int,bool){return false;}
    virtual void submit(const Pose&,const FrameInput&,const Atlas&)=0;
    virtual Output take()=0; // oldest completed submission
    virtual int pending()const=0;
    virtual int slots()const=0;
    Output render(const Pose& pose,const FrameInput& req,const Atlas& font){
        submit(pose,req,font);return take();
    }
    void drain(){while(pending())take();}
};
std::unique_ptr<Renderer> cpu(const Scene&,int threads=0);
float film(float value,float exposure);
void computeHistory(const FrameInput&,std::vector<Feature>&,const std::vector<Feature>&,Jobs&);
Cell mapCell(int x,int y,const FrameInput&,const std::vector<Feature>&,const Grid& previous,const Atlas&,bool outdoor=false,bool optical=false);
}
