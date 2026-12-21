#pragma once
#include "context.hpp"
namespace astra::vk {
struct Instance {
    std::array<F4,3> inverse,previous;
    U4 meta; // triangle base, material override, visibility, paired emitter
    F4 tint;
};
struct MaterialData {
    F4 albedo,emission,more;
    static MaterialData pack(const Material& v){
        return {{v.albedo,v.roughness},{v.emission,v.metal},{v.variation,v.transmission,v.ior,float(v.finish)}};
    }
};
struct LightData {
    F4 position,direction,power,probability;
    U4 data;
};
static_assert(sizeof(Instance)==128&&sizeof(MaterialData)==48&&sizeof(LightData)==80);
struct HandleArray {
    VkDevice device=VK_NULL_HANDLE;
    std::vector<VkAccelerationStructureKHR> items;
    HandleArray()=default;
    HandleArray(const HandleArray&)=delete;
    ~HandleArray(){clear();}
    void clear();
    VkAccelerationStructureKHR add(VkAccelerationStructureTypeKHR,const Buffer&,Bytes offset,Bytes size);
};
struct Acceleration {
    Context& c;
    Buffer vertices,faces,materials,memory,topMemory,topScratch;
    HandleArray bottom,top;
    std::vector<Bytes> addresses;
    std::vector<U> offsets;
    std::vector<VkAccelerationStructureInstanceKHR> cached;
    std::vector<std::pair<std::uint64_t,U>> packed;
    Bytes compactBefore=0,compactAfter=0;
    bool constructed=false,dirty=true;
    U refits=0,instanceCount=0,activeCount=0,priorCount=0;
    explicit Acceleration(Context& ctx):c(ctx){}
    void initialize(const Scene& s);
    void writeInstances(const Pose&,const std::vector<U>& emitter,Buffer& instances,Buffer& hardware,std::vector<std::uint64_t>& versions,bool cut);
    void record(VkCommandBuffer,const Buffer& hardware);
    Bytes size()const{return memory.size+topMemory.size+topScratch.size;}
};
}
