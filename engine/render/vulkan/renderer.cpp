#include "engine/core/performance.hpp"
#include "accel.hpp"
#include "display.hpp"
#include "engine/render/lighting.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <deque>
namespace astra::vk {
namespace {
constexpr U maxFrames=3;
struct CountBlock {U4 low,high;};
constexpr U bindings=14;
constexpr auto storage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
constexpr auto upload=Buffer::Place::Upload,download=Buffer::Place::Readback;
struct CameraData {
    F4 eye,right,up,forward;
    explicit CameraData(const View& v):eye(v.eye,v.ortho),right(v.right,v.halfX),up(v.up,v.halfY),forward(v.forward){}
};
struct Params {
    CameraData camera,last;
    U4 grid,control,seeds,counts;
    F4 env,lightScale,mapping,reuse;
    Air air;
    WaterFrame water;
};
struct Dictionary {std::array<Glyph,94> entries;std::array<U,256> ramp;};
static_assert(sizeof(Params)==416+sizeof(WaterFrame)&&sizeof(Dictionary)==8544);
struct Frame {
    VkFence fence=VK_NULL_HANDLE;
    VkCommandBuffer cmd=VK_NULL_HANDLE;
    VkDescriptorSet set=VK_NULL_HANDLE;
    VkQueryPool query=VK_NULL_HANDLE;
    Buffer params,instances,hardware,lights,type,readback,diagnostics,counters;
    std::vector<std::uint64_t> versions;
    Clock::time_point start;
    int width=0,height=0;
    bool debug=false;
    Statistics stats;
};
class Gpu final:public Renderer {
    const Scene& scene;
    Context c;
    Acceleration accel;
    std::unique_ptr<Display> display;
    LightTable table;
    VkDescriptorSetLayout setLayout=VK_NULL_HANDLE;
    VkDescriptorPool pool=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    std::array<VkPipeline,3> pipeline{};
    std::array<Frame,maxFrames> frames;
    Buffer probes;
    std::array<Buffer,2> features,cell;
    U head=0,inFlight=0,issued=0,depth=1;
    U capacity=0,probeCapacity=0;
    std::deque<Output> ready;
    bool metrics=false;
    Bytes mem=0;
    double compileMs=0;
    std::filesystem::path shaderDirectory;
    bool optical=false;
    VkPipeline createProgram(std::string_view stage,bool useOptics);
    void setupPrograms(const VulkanOptions&);
    void createSlot(Frame&);
    void bindingsFor(Frame&,U parity);
    void reserve(U count,U samples);
    void record(Frame&,const FrameInput&,U parity);
    Output harvest();
    void dispatch(VkCommandBuffer,U kernel,U size,U a=0,U b=1,U offset=0);
public:
    explicit Gpu(const Scene& world):scene(world),accel(c){}
    void start(const VulkanOptions&);
    ~Gpu()override;
    std::string name()const override{return std::string(c.adapter.props.deviceName)+" / Vulkan ray query";}
    void submit(const Pose&,const FrameInput&,const Atlas&)override;
    void updateMaterials()override{
        drain();
        if(accel.materials.size!=scene.materials.size()*sizeof(MaterialData))throw std::runtime_error("Material count changed, rebuild the scene");
        // Editors may introduce the first dielectric or remove the last
        // one. Swap the trace pipeline only after pending work has finished
        // and the new program has compiled successfully.
        if(optical!=scene.usesOptics()){
            auto fresh=createProgram("trace",!optical);
            vkDestroyPipeline(c.dev,pipeline[0],nullptr);
            pipeline[0]=fresh;optical=!optical;
        }
        Buffer staging;staging.create(c,accel.materials.size,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,upload);
        auto* item=static_cast<MaterialData*>(staging.map);
        for(auto& v:scene.materials)*item++=MaterialData::pack(v);
        staging.flush();
        c.immediate([&](auto cmd){
            barrier(cmd,compute,readShader,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT);
            staging.copy(cmd,accel.materials);
            barrier(cmd,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,compute,readShader);
        });
    }
    bool present(const Grid& g,const Atlas& atlas,int w,int h,bool check)override{
        return display&&display->show(g,atlas,w,h,check);
    }
    int pending()const override{return int(inFlight+ready.size());}
    int slots()const override{return int(depth);}
    Output take()override;
};
VkPipeline Gpu::createProgram(std::string_view stage,bool useOptics){
    // Keep temporal weather sampling invariant across long-running
    // dispatches, without altering existing indoor/space calibration.
    auto file=std::string(stage)+(scene.climate.enabled?".stable.spv":".spv");
    if(stage=="trace"&&useOptics)file="optics.stable.spv";
    auto data=readBytes(shaderDirectory/file,8ull<<20);
    if(data.size()%4||data.size()<20)throw std::runtime_error("Bad SPIR-V size");
    std::vector<U> words(data.size()/4);std::memcpy(words.data(),data.data(),data.size());
    if(words[0]!=0x07230203u)throw std::runtime_error("Bad SPIR-V signature");
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize=data.size();ci.pCode=words.data();VkShaderModule mod;
    ASTRA_VK(vkCreateShaderModule(c.dev,&ci,nullptr,&mod));
    VkComputePipelineCreateInfo piInfo{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    piInfo.layout=layout;piInfo.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    piInfo.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;piInfo.stage.module=mod;piInfo.stage.pName="main";
    VkPipeline program=VK_NULL_HANDLE;
    auto result=vkCreateComputePipelines(c.dev,c.cache,1,&piInfo,nullptr,&program);
    vkDestroyShaderModule(c.dev,mod,nullptr);check(result,"vkCreateComputePipelines");
    return program;
}
void Gpu::setupPrograms(const VulkanOptions& opt){
    shaderDirectory=opt.shaderDirectory;
    optical=scene.usesOptics();
    std::array<VkDescriptorSetLayoutBinding,bindings> slots{};
    for(U i=0;i<bindings;++i){
        slots[i].binding=i;slots[i].descriptorCount=1;slots[i].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
        slots[i].descriptorType=i==0?VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    VkDescriptorSetLayoutCreateInfo si{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    si.bindingCount=bindings;si.pBindings=slots.data();
    ASTRA_VK(vkCreateDescriptorSetLayout(c.dev,&si,nullptr,&setLayout));
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(U4)};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount=1;li.pSetLayouts=&setLayout;li.pushConstantRangeCount=1;li.pPushConstantRanges=&range;
    ASTRA_VK(vkCreatePipelineLayout(c.dev,&li,nullptr,&layout));
    VkDescriptorPoolSize types[2]={{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,depth},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,depth*(bindings-1)}};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets=depth;poolInfo.poolSizeCount=2;poolInfo.pPoolSizes=types;
    ASTRA_VK(vkCreateDescriptorPool(c.dev,&poolInfo,nullptr,&pool));
    auto t=Clock::now();
    U i=0;
    for(const char* stage:{"trace","history","map"}){
        pipeline[i++]=createProgram(stage,optical);
    }
    compileMs=ms(t);
}
void Gpu::createSlot(Frame& f){
    f.cmd=c.command();
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    ASTRA_VK(vkCreateFence(c.dev,&fi,nullptr,&f.fence));
    VkDescriptorSetAllocateInfo sets{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    sets.descriptorPool=pool;sets.descriptorSetCount=1;sets.pSetLayouts=&setLayout;
    ASTRA_VK(vkAllocateDescriptorSets(c.dev,&sets,&f.set));
    if(metrics){
        VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};qi.queryType=VK_QUERY_TYPE_TIMESTAMP;qi.queryCount=6;
        ASTRA_VK(vkCreateQueryPool(c.dev,&qi,nullptr,&f.query));
    }
    f.params.create(c,sizeof(Params),storage,upload);
    f.instances.create(c,scene.objects.size()*sizeof(Instance),storage,upload);
    f.hardware.create(c,scene.objects.size()*sizeof(VkAccelerationStructureInstanceKHR),VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR|addressUsage,upload);
    f.lights.create(c,std::max<Size>(1,3*scene.lights.size())*sizeof(LightData),storage,upload);
    f.type.create(c,sizeof(Dictionary),storage,upload);
    f.counters.create(c,sizeof(CountBlock),storage|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
}
void Gpu::start(const VulkanOptions& opts){
    requireHostMemory(scene.bytes()+scene.triangleCount()*12+scene.objects.size()*640,"GPU staging");
    c.init(opts);depth=std::clamp(opts.queueDepth,1u,maxFrames);metrics=c.adapter.timestampBits>0;
    setupPrograms(opts);accel.initialize(scene);
    if(opts.window){display=std::make_unique<Display>(c);display->initialize(opts);}
    for(U i=0;i<depth;++i)createSlot(frames[i]);
    if(c.runtime.errors>0)throw std::runtime_error("Vulkan validation error at startup");
}
Gpu::~Gpu(){
    if(!c.dev)return;
    if(inFlight)vkQueueWaitIdle(c.queue);
    display.reset();
    for(auto& f:frames){
        if(f.query)vkDestroyQueryPool(c.dev,f.query,nullptr);
        if(f.fence)vkDestroyFence(c.dev,f.fence,nullptr);
    }
    if(pool)vkDestroyDescriptorPool(c.dev,pool,nullptr);
    for(auto pf:pipeline)if(pf)vkDestroyPipeline(c.dev,pf,nullptr);
    if(layout)vkDestroyPipelineLayout(c.dev,layout,nullptr);
    if(setLayout)vkDestroyDescriptorSetLayout(c.dev,setLayout,nullptr);
}
void Gpu::reserve(U count,U samples){
    if(count<=capacity&&count*samples<=probeCapacity)return;
    U cells=std::max(capacity,U(alignUp(count,256)));
    U probesNeeded=std::max(probeCapacity,U(alignUp(count*samples,256)));
    if(Bytes(probesNeeded)*112>c.adapter.props.limits.maxStorageBufferRange)
        throw std::runtime_error("Sample grid exceeds adapter storage range. Reduce grid size or samples per cell.");
    while(inFlight)ready.push_back(harvest());
    // Construct a complete replacement before publishing any sizes. A
    // rejected 4K export must not invalidate a smaller live preview.
    std::array<Buffer,2> nextFeatures,nextCells;
    std::array<Buffer,maxFrames> readbacks;
    Buffer nextProbes;
    if(cells>capacity){
        for(U i=0;i<2;++i){
            nextFeatures[i].create(c,cells*sizeof(Feature),storage|VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
            nextCells[i].create(c,cells*sizeof(Cell),storage|VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        }
        for(U i=0;i<depth;++i)readbacks[i].create(c,cells*sizeof(Cell)+sizeof(CountBlock),VK_BUFFER_USAGE_TRANSFER_DST_BIT,download);
    }
    if(probesNeeded>probeCapacity)nextProbes.create(c,probesNeeded*112ull,storage);
    if(cells>capacity){
        features=std::move(nextFeatures);cell=std::move(nextCells);
        for(U i=0;i<depth;++i)frames[i].readback=std::move(readbacks[i]);
        capacity=cells;
    }
    if(probesNeeded>probeCapacity){probeCapacity=probesNeeded;probes=std::move(nextProbes);}
    mem=c.resident();
}
void Gpu::bindingsFor(Frame& f,U parity){
    std::array<VkWriteDescriptorSet,bindings> writes{};
    std::array<VkDescriptorBufferInfo,bindings> infos{};
    std::array<const Buffer*,bindings> buf={nullptr,&f.params,&accel.vertices,&accel.faces,&f.instances,&accel.materials,
        &f.lights,&probes,&features[parity],&features[1-parity],&f.type,&cell[parity],&cell[1-parity],&f.counters};
    VkWriteDescriptorSetAccelerationStructureKHR as{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
    as.accelerationStructureCount=1;as.pAccelerationStructures=accel.top.items.data();
    for(U i=0;i<bindings;++i){
        auto& w=writes[i];w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet=f.set;w.dstBinding=i;w.descriptorCount=1;
        if(i==0){w.descriptorType=VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;w.pNext=&as;}
        else{w.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;infos[i]=buf[i]->binding();w.pBufferInfo=&infos[i];}
    }
    vkUpdateDescriptorSets(c.dev,bindings,writes.data(),0,nullptr);
}
void Gpu::dispatch(VkCommandBuffer cmd,U kernel,U size,U a,U b,U offset){
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline[kernel]);
    U limit=std::min(4096u,c.adapter.props.limits.maxComputeWorkGroupCount[0])*64u;
    for(U start=0;start<size;start+=limit){
        U end=std::min(start+limit,size);U4 params{offset+start,offset+end,a,b};
        vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(params),&params);
        vkCmdDispatch(cmd,(end-start+63)/64,1,1);
    }
}
void Gpu::record(Frame& f,const FrameInput& input,U parity){
    auto cmd=f.cmd;ASTRA_VK(vkResetCommandBuffer(cmd,0));begin(cmd);
    auto stamp=[&](U i){if(metrics)vkCmdWriteTimestamp2(cmd,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,f.query,i);};
    if(metrics)vkCmdResetQueryPool(cmd,f.query,0,6);
    // Single compute/transfer queue. Ping-pong history must outlive readers in the previous submission.
    barrier(cmd,compute|transfer,writeShader|readShader|VK_ACCESS_2_TRANSFER_READ_BIT,compute|transfer,
        readShader|writeShader|VK_ACCESS_2_TRANSFER_WRITE_BIT);
    stamp(0);
    vkCmdFillBuffer(cmd,f.counters.buffer,0,VK_WHOLE_SIZE,0);
    accel.record(cmd,f.hardware);
    barrier(cmd,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,compute,readShader|writeShader);
    stamp(1);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&f.set,0,nullptr);
    U count=U(f.width*f.height);
    // Split expensive offline work along both sample and cell axes. Keep
    // the ordinary interactive graph a single submission. The worst-case
    // budget counts every possible shadow and every continuation, including
    // early exits and roulette paths that never actually reach that cost.
    auto& q=input.settings;
    U n=count*U(q.samples);
    U depthLimit=q.integrator==Integrator::Direct?1u:U(q.bounces);
    U rays=depthLimit*(1u+U(q.ao>0)+(q.shadows?table.suns+U(q.localLights):0u));
    if(optical){
        U extra=table.suns>0&&scene.hydrology.enabled?table.suns-1:table.suns;
        if(table.entries.size()>table.suns)extra+=U(q.localLights);
        U interfaces=q.integrator==Integrator::Direct?std::min(2u,U(scene.hydrology.interfaces)):U(scene.hydrology.interfaces);
        rays=(interfaces+4)*(1u+(q.shadows?extra+1:0))+1;
        if(q.shadows&&scene.hydrology.enabled)rays+=U(scene.hydrology.steps)+6;
    }
    constexpr U budget=96u<<20;
    U remaining=budget;
    for(U a=0;a<U(q.spp);a+=8){
        U b=std::min(U(q.spp),a+8),cost=(b-a)*rays;
        U first=0;
        while(first<n){
            if(remaining<cost){
                ASTRA_VK(vkResetFences(c.dev,1,&f.fence));c.submit(cmd,f.fence);
                wait(c,f.fence);ASTRA_VK(vkResetCommandBuffer(cmd,0));begin(cmd);
                vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&f.set,0,nullptr);
                barrier(cmd,compute,writeShader,compute,readShader|writeShader);
                remaining=budget;
            }
            U work=std::min(n-first,remaining/cost);
            dispatch(cmd,0,work,a,b,first);
            first+=work;remaining-=work*cost;
        }
        barrier(cmd,compute,writeShader,compute,readShader|writeShader);
    }
    stamp(2);
    dispatch(cmd,1,count);
    barrier(cmd,compute,writeShader,compute,readShader);stamp(3);
    dispatch(cmd,2,count);
    barrier(cmd,compute,writeShader,transfer,VK_ACCESS_2_TRANSFER_READ_BIT);stamp(4);
    f.counters.copy(cmd,f.readback,sizeof(CountBlock));cell[parity].copy(cmd,f.readback,count*sizeof(Cell),0,sizeof(CountBlock));
    if(f.debug)features[parity].copy(cmd,f.diagnostics,count*sizeof(Feature));
    barrier(cmd,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    stamp(5);
    ASTRA_VK(vkResetFences(c.dev,1,&f.fence));c.submit(cmd,f.fence);
}
void Gpu::submit(const Pose& pose,const FrameInput& input,const Atlas& font){
    auto t=Clock::now();
    if(U(pending())>=depth)throw std::runtime_error("Frame queue is full");
    auto& s=input.settings;s.validate();
    auto& map=s.ascii;
    U cols=U(input.view.cols),rows=U(input.view.rows);
    if(!cols||!rows||cols>2048||rows>1024||cols*rows>524288)throw std::runtime_error("Invalid grid dimensions");
    if(!(issued%60)||cols*rows>capacity||cols*rows*U(s.samples)>probeCapacity)c.refreshAllowance(issued);
    reserve(cols*rows,U(s.samples));
    Frame& f=frames[(head+inFlight)%depth];
    f.start=t;f.width=int(cols);f.height=int(rows);f.debug=input.diagnostics;
    if(f.debug&&f.diagnostics.size<cols*rows*sizeof(Feature)){
        f.diagnostics.create(c,cols*rows*sizeof(Feature),VK_BUFFER_USAGE_TRANSFER_DST_BIT,download);mem=c.resident();
    }
    table.build(pose);
    accel.writeInstances(pose,table.byObject,f.instances,f.hardware,f.versions,input.reset);
    if((table.entries.size()+table.nodes.size())*sizeof(LightData)>f.lights.size)throw std::runtime_error("More lights than allocated");
    auto* lights=static_cast<LightData*>(f.lights.map);
    for(auto& l:table.entries){
        auto& v=l.light;*lights++={{v.position,v.radius},{v.direction,v.inner},{v.power,v.outer},
                {l.flux,0,0,0},{U(v.kind),v.emitter,0,0}};
    }
    for(const auto& node:table.nodes){
        *lights++={{node.center,node.flux},{node.half,0},node.slabLo,node.slabHi,{node.split,node.left,node.right,node.leaf}};
    }
    f.lights.flush();
    U flags=(s.shadows?1u:0u)|((input.reset||!issued)?2u:0u)|(map.uniformInk?4u:0u)|(font.alphabet.find('.')!=std::string::npos?8u:0u)|(pose.water.active()?16u:0u);
    Params params{CameraData(input.view),CameraData(input.previous),{cols,rows,U(s.samples),U(s.spp)},
        {U(s.integrator),U(s.bounces),U(s.localLights),flags},{scene.seed,s.seed,s.fixedNoise?0u:input.number,U(font.glyphs.size())},
        {table.suns,U(table.entries.size()),U(map.palette),U(map.mapping)},
        {scene.sky,scene.stars},{s.sunScale,s.skyScale,s.ao,s.stopError},
        {map.exposure,map.contrast,map.edges,map.bloom},{s.reprojection?s.temporal:0.f,map.stability,0,0},pose.air,pose.water};
    f.params.assign(&params,sizeof(params));f.params.flush();
    if(font.glyphs.empty()||font.glyphs.size()>94)throw std::runtime_error("Uncalibrated font");
    f.type.assign(font.glyphs.data(),font.glyphs.size()*sizeof(Glyph));
    f.type.assign(font.ramp.data(),sizeof(font.ramp),offsetof(Dictionary,ramp));f.type.flush();
    U parity=issued&1u;
    bindingsFor(f,parity);
    f.stats={};f.stats.measure(pose);
    f.stats.geometryBytes=scene.bytes();f.stats.gpuBytes=mem;f.stats.accelBytes=accel.size();f.stats.frame=input.number;
    f.stats.gpuBudget=c.allowance;f.stats.gpuTotal=c.adapter.total;f.stats.driver=c.adapter.props.driverVersion;f.stats.queued=inFlight+1;
    f.stats.shaderMs=compileMs;f.stats.cachedBytes=c.cacheLoaded;f.stats.blasBytes=accel.compactAfter;f.stats.blasRawBytes=accel.compactBefore;
    record(f,input,parity);++inFlight;++issued;
    f.stats.prepareMs=ms(t);
}
Output Gpu::harvest(){
    if(!inFlight)throw std::runtime_error("No pending GPU work");
    auto& f=frames[head];wait(c,f.fence);
    if(c.runtime.errors)throw std::runtime_error("Vulkan validation failed during frame");
    Output output;auto& g=output.grid;g.reset(f.width,f.height);
    f.readback.invalidate();
    CountBlock count{};std::memcpy(&count,f.readback.map,sizeof(count));auto counts=count.low;
    std::memcpy(g.cells.data(),static_cast<unsigned char*>(f.readback.map)+sizeof(count),g.cells.size()*sizeof(Cell));
    if(f.debug){
        f.diagnostics.invalidate();output.features.resize(g.cells.size());
        std::memcpy(output.features.data(),f.diagnostics.map,output.features.size()*sizeof(Feature));
    }
    auto& stats=f.stats;stats.rays=counts.x+(Bytes(count.high.x)<<32);stats.primary=counts.y;stats.hits=counts.z;
    stats.paths=counts.y;stats.secondary=counts.w+(Bytes(count.high.y)<<32);
    if(metrics){
        std::uint64_t v[6]{};ASTRA_VK(vkGetQueryPoolResults(c.dev,f.query,0,6,sizeof(v),v,sizeof(v[0]),VK_QUERY_RESULT_64_BIT));
        const auto mask=~std::uint64_t(0)>>(64-c.adapter.timestampBits);
        auto dt=[&](int i){return double((v[i+1]-v[i])&mask)*c.adapter.props.limits.timestampPeriod/1.e6;};
        stats.asMs=dt(0);stats.lightingMs=dt(1);stats.historyMs=dt(2);stats.mappingMs=dt(3);stats.readbackMs=dt(4);
    }
    stats.latencyMs=ms(f.start);output.stats=stats;head=(head+1)%depth;--inFlight;
    return output;
}
Output Gpu::take(){
    if(ready.empty())return harvest();
    auto result=std::move(ready.front());ready.pop_front();return result;
}
}
}
namespace astra {
std::unique_ptr<Renderer> vulkan(const Scene& scene,const VulkanOptions& options){
    auto gpu=std::make_unique<vk::Gpu>(scene);
    gpu->start(options);return gpu;
}
}
