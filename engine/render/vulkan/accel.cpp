#include "accel.hpp"
#include <algorithm>
#include <vector>
namespace astra::vk {
using AS=VkAccelerationStructureKHR;
using Build=VkAccelerationStructureBuildGeometryInfoKHR;
using Range=VkAccelerationStructureBuildRangeInfoKHR;
using Sizes=VkAccelerationStructureBuildSizesInfoKHR;
using Geo=VkAccelerationStructureGeometryKHR;
constexpr auto BLAS=VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
constexpr auto TLAS=VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
constexpr auto asStorage=VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR|addressUsage;
constexpr auto asInput=VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR|addressUsage;
constexpr auto storage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
constexpr auto bottomFlags=VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR|VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
constexpr auto topFlags=VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR|VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
void HandleArray::clear(){
    for(auto h:items)if(h)vkDestroyAccelerationStructureKHR(device,h,nullptr);
    items.clear();
}
AS HandleArray::add(VkAccelerationStructureTypeKHR kind,const Buffer& data,Bytes offset,Bytes size){
    if(size+offset>data.size||offset%256)throw std::runtime_error("Invalid AS buffer range");
    VkAccelerationStructureCreateInfoKHR ci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
    ci.buffer=data.buffer;ci.offset=offset;ci.size=size;ci.type=kind;
    items.push_back(VK_NULL_HANDLE);
    ASTRA_VK(vkCreateAccelerationStructureKHR(device,&ci,nullptr,&items.back()));return items.back();
}
namespace {
Build createInfo(Geo& geo,bool top){
    Build build{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
    build.type=top?TLAS:BLAS;build.flags=top?topFlags:bottomFlags;
    build.mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.geometryCount=1;build.pGeometries=&geo;
    return build;
}
Geo topGeometry(VkDeviceAddress address=0){
    Geo geo{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
    geo.geometryType=VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geo.geometry.instances.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geo.geometry.instances.data.deviceAddress=address;return geo;
}
Sizes querySize(Context& c,Build& build,U primitives){
    Sizes sizes{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(c.dev,VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,&build,&primitives,&sizes);
    if(sizes.accelerationStructureSize==0)throw std::runtime_error("Invalid AS build size");
    return sizes;
}
struct Query {
    VkDevice device;
    VkQueryPool pool=VK_NULL_HANDLE;
    ~Query(){if(pool)vkDestroyQueryPool(device,pool,nullptr);}
};
}
void Acceleration::initialize(const Scene& s){
    if(!vkCreateAccelerationStructureKHR||!vkCmdBuildAccelerationStructuresKHR||!vkGetAccelerationStructureBuildSizesKHR)
        throw std::runtime_error("Ray-query entry points unavailable");
    instanceCount=U(s.objects.size());
    if(instanceCount>c.adapter.accel.maxInstanceCount||instanceCount>0xffffffu)throw std::runtime_error("Too many instances");
    bottom.device=top.device=c.dev;
    U count=U(s.meshes.size());Bytes nv=0,nt=s.triangleCount();
    for(auto& m:s.meshes)nv+=m.vertices.size();
    Buffer index;
    vertices.create(c,nv*sizeof(Vertex),asInput|storage|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    faces.create(c,nt*sizeof(Triangle),storage|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    index.create(c,nt*sizeof(U)*3,asInput|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    materials.create(c,s.materials.size()*sizeof(MaterialData),storage|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    std::vector<Geo> geom(count);
    std::vector<Build> builds(count);
    std::vector<Range> ranges(count);
    std::vector<Sizes> sizes(count);
    Bytes alignment=std::max<Bytes>(256,c.adapter.accel.minAccelerationStructureScratchOffsetAlignment);
    Bytes largestScratch=0;
    U iVert=0,iFace=0;
    {
        Bytes fb=vertices.size,ib=fb+faces.size,mb=alignUp(ib+index.size,16);
        Buffer staging;staging.create(c,mb+materials.size,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,Buffer::Place::Upload);
        auto* data=static_cast<std::byte*>(staging.map);
        auto* tris=reinterpret_cast<Triangle*>(data+fb);
        auto* idx=reinterpret_cast<U*>(data+ib);
        for(U i=0;i<count;++i){
            const auto& m=s.meshes[i];U num=U(m.triangles.size());
            if(num>c.adapter.accel.maxPrimitiveCount)throw std::runtime_error("Mesh exceeds BLAS primitive limit");
            offsets.push_back(iFace);
            staging.assign(m.vertices.data(),m.vertices.size()*sizeof(Vertex),iVert*sizeof(Vertex));
            auto& g=geom[i];g.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
            g.geometryType=VK_GEOMETRY_TYPE_TRIANGLES_KHR;g.flags=VK_GEOMETRY_OPAQUE_BIT_KHR;
            auto& tri=g.geometry.triangles;
            tri.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
            tri.vertexFormat=VK_FORMAT_R32G32B32_SFLOAT;
            tri.vertexData.deviceAddress=vertices.address+Bytes(iVert)*sizeof(Vertex);tri.vertexStride=sizeof(Vertex);
            tri.maxVertex=U(m.vertices.size()-1);tri.indexType=VK_INDEX_TYPE_UINT32;
            tri.indexData.deviceAddress=index.address+Bytes(iFace)*3*sizeof(U);
            builds[i]=createInfo(g,false);ranges[i].primitiveCount=num;
            sizes[i]=querySize(c,builds[i],num);
            compactBefore+=alignUp(sizes[i].accelerationStructureSize,256);
            largestScratch=std::max(largestScratch,sizes[i].buildScratchSize);
            for(auto& t:m.triangles){
                // AS indices are local to the mesh, shader vertex fetches are flattened.
                *idx++=t.a;*idx++=t.b;*idx++=t.c;
                *tris++={iVert+t.a,iVert+t.b,iVert+t.c,t.material};
            }
            iVert+=U(m.vertices.size());iFace+=num;
        }
        auto* mat=reinterpret_cast<MaterialData*>(data+mb);
        for(auto& v:s.materials)*mat++=MaterialData::pack(v);
        staging.flush();
        c.immediate([&](auto cmd){
            staging.copy(cmd,vertices,vertices.size);staging.copy(cmd,faces,faces.size,fb);
            staging.copy(cmd,index,index.size,ib);staging.copy(cmd,materials,materials.size,mb);
            barrier(cmd,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,accelStage|compute,readShader);
        });
    }
    // Temporary build storage is released as soon as compact copy fences complete.
    {
        Buffer raw,scratch;HandleArray temporary;temporary.device=c.dev;
        raw.create(c,compactBefore,asStorage,Buffer::Place::Gpu,256);
        scratch.create(c,largestScratch,storage|addressUsage,Buffer::Place::Gpu,alignment);
        Query q{c.dev};
        VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qi.queryType=VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;qi.queryCount=count;
        ASTRA_VK(vkCreateQueryPool(c.dev,&qi,nullptr,&q.pool));
        Bytes offset=0;
        for(U i=0;i<count;++i){
            builds[i].dstAccelerationStructure=temporary.add(BLAS,raw,offset,sizes[i].accelerationStructureSize);
            builds[i].scratchData.deviceAddress=scratch.address;
            offset+=alignUp(sizes[i].accelerationStructureSize,256);
        }
        c.immediate([&](auto cmd){
            vkCmdResetQueryPool(cmd,q.pool,0,count);
            for(U i=0;i<count;++i){
                const Range* p=&ranges[i];vkCmdBuildAccelerationStructuresKHR(cmd,1,&builds[i],&p);
                barrier(cmd,accelStage,writeAS|readAS,accelStage,writeAS|readAS);
            }
            vkCmdWriteAccelerationStructuresPropertiesKHR(cmd,count,temporary.items.data(),qi.queryType,q.pool,0);
        });
        std::vector<Bytes> result(count);
        ASTRA_VK(vkGetQueryPoolResults(c.dev,q.pool,0,count,count*sizeof(Bytes),result.data(),sizeof(Bytes),VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT));
        for(auto bytes:result){
            if(bytes==0||bytes>compactBefore)throw std::runtime_error("Invalid BLAS compaction query");
            compactAfter+=alignUp(bytes,256);
        }
        memory.create(c,compactAfter,asStorage,Buffer::Place::Gpu,256);
        offset=0;
        for(auto bytes:result){bottom.add(BLAS,memory,offset,bytes);offset+=alignUp(bytes,256);}
        c.immediate([&](auto cmd){
            barrier(cmd,accelStage,writeAS,accelStage,readAS);
            for(U i=0;i<count;++i){
                VkCopyAccelerationStructureInfoKHR cp{VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR};
                cp.src=temporary.items[i];cp.dst=bottom.items[i];cp.mode=VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR;
                vkCmdCopyAccelerationStructureKHR(cmd,&cp);
            }
            barrier(cmd,accelStage,writeAS,accelStage|compute,readAS);
        });
    }
    for(auto handle:bottom.items){
        VkAccelerationStructureDeviceAddressInfoKHR info{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
        info.accelerationStructure=handle;
        Bytes addr=vkGetAccelerationStructureDeviceAddressKHR(c.dev,&info);
        if(!addr)throw std::runtime_error("Empty BLAS address");
        addresses.push_back(addr);
    }
    auto g=topGeometry();auto build=createInfo(g,true);auto z=querySize(c,build,instanceCount);
    topMemory.create(c,z.accelerationStructureSize,asStorage,Buffer::Place::Gpu,256);
    topScratch.create(c,std::max(z.buildScratchSize,z.updateScratchSize),storage|addressUsage,Buffer::Place::Gpu,alignment);
    top.add(TLAS,topMemory,0,z.accelerationStructureSize);
    cached.resize(instanceCount);
}
void Acceleration::writeInstances(const Pose& pose,const std::vector<U>& emitter,Buffer& instances,Buffer& hardware,std::vector<std::uint64_t>& versions,bool cut){
    // A hard cut must be independent of the preceding refit topology, e.g.
    // when verifying a loop after thousands of changing transforms.
    if(cut)constructed=false;
    if(pose.draws.size()!=instanceCount)throw std::runtime_error("Instance count changed without scene rebuild");
    // Stream active instances into a compact TLAS. The shader table remains
    // addressable by the stable object ID used by picking and reprojection.
    activeCount=std::max(1u,U(pose.resident.size()));
    if(activeCount>instanceCount)throw std::runtime_error("Invalid resident count");
    dirty=!constructed||activeCount!=priorCount;
    auto* dst=static_cast<Instance*>(instances.map);
    auto write=[&](U j){
        U i=pose.resident.empty()?0:pose.resident[j];
        auto& d=pose.draws.at(i);VkAccelerationStructureInstanceKHR desc{};
        auto rows=d.world.rows();std::memcpy(&desc.transform,rows.data(),sizeof(desc.transform));
        desc.instanceCustomIndex=i;desc.mask=d.mask&255;
        desc.flags=VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        desc.accelerationStructureReference=addresses.at(d.mesh);
        if(std::memcmp(&cached[j],&desc,sizeof(desc))!=0){dirty=true;cached[j]=desc;}
        dst[i]={d.inverse.rows(),d.previous.rows(),{offsets[d.mesh],d.material,d.mask,emitter[i]},{d.tint,0,0,0}};
    };
    // The shader table belongs to a fenced frame slot. The ordered TLAS
    // descriptors belong to the queue. Both must match before a page can
    // be skipped, especially after a cut or a preceding page's LOD change.
    versions.resize(pose.pages.size());
    packed.resize(pose.pages.size());
    U next=0;
    for(U k=0;k<pose.pages.size();++k){
        auto& page=pose.pages[k];
        while(next<page.start)write(next++);
        U end=page.start+U(page.active.size());
        auto key=std::pair{page.revision,page.start};
        if(key!=packed[k]||versions[k]!=page.revision){
            while(next<end)write(next++);
            packed[k]=key;versions[k]=page.revision;
        }else next=end;
    }
    while(next<activeCount)write(next++);
    if(dirty){hardware.assign(cached.data(),activeCount*sizeof(cached[0]));hardware.flush();}
    instances.flush();
}
void Acceleration::record(VkCommandBuffer cmd,const Buffer& hardware){
    if(!dirty)return;
    auto geo=topGeometry(hardware.address);auto info=createInfo(geo,true);
    info.dstAccelerationStructure=top.items.front();info.scratchData.deviceAddress=topScratch.address;
    if(constructed&&activeCount==priorCount&&refits<150){info.mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;info.srcAccelerationStructure=info.dstAccelerationStructure;++refits;}
    else refits=0;
    priorCount=activeCount;
    Range r{activeCount,0,0,0};const Range* range=&r;
    barrier(cmd,compute|accelStage,readAS|writeAS,accelStage,readAS|writeAS);
    vkCmdBuildAccelerationStructuresKHR(cmd,1,&info,&range);
    barrier(cmd,accelStage,writeAS,compute,readAS);constructed=true;
}
}
