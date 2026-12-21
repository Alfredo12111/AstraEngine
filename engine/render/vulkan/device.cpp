#include "context.hpp"
#ifdef ASTRA_DESKTOP
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif
#include <iostream>
#include <sstream>
#include <cstdlib>
#include <fstream>
namespace astra::vk {
void check(VkResult result,const char* operation){
    if(result!=VK_SUCCESS){
        std::string message=result==VK_ERROR_DEVICE_LOST?"Vulkan device lost":result==VK_ERROR_OUT_OF_DEVICE_MEMORY?"GPU allocation failed":
            result==VK_TIMEOUT?"Vulkan fence timeout":"Vulkan error";
        throw std::runtime_error(message+" ("+std::to_string(int(result))+") in "+operation);
    }
}
namespace {
template<class T,class Call>std::vector<T> list(Call&& fn){
    U n=0;ASTRA_VK(fn(&n,nullptr));std::vector<T> result(n);
    if(n)ASTRA_VK(fn(&n,result.data()));result.resize(n);return result;
}
bool extension(const std::vector<VkExtensionProperties>& props,const char* name){
    for(auto& p:props)if(std::strcmp(p.extensionName,name)==0)return true;
    return false;
}
VKAPI_ATTR VkBool32 VKAPI_CALL report(VkDebugUtilsMessageSeverityFlagBitsEXT severity,VkDebugUtilsMessageTypeFlagsEXT,
                    const VkDebugUtilsMessengerCallbackDataEXT* d,void* opaque){
    auto* r=static_cast<Runtime*>(opaque);
    if(severity&VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)++r->errors;
    std::cerr<<"[VK] "<<d->pMessage<<"\n";return VK_FALSE;
}
}
void Runtime::initialize(bool debug,void* window){
    ASTRA_VK(volkInitialize());
    if(volkGetInstanceVersion()<VK_API_VERSION_1_3)throw std::runtime_error("Vulkan 1.3 loader unavailable");
    VkApplicationInfo info{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    info.apiVersion=VK_API_VERSION_1_3;info.pApplicationName="Astra";info.pEngineName="Astra ASCII";info.applicationVersion=VK_MAKE_VERSION(1,0,0);
    auto layers=list<VkLayerProperties>(vkEnumerateInstanceLayerProperties);
    auto ext=list<VkExtensionProperties>([](U* n,VkExtensionProperties* e){return vkEnumerateInstanceExtensionProperties(nullptr,n,e);});
    std::vector<const char*> enabled;
    if(window){
#ifdef ASTRA_DESKTOP
        U count=0;auto required=glfwGetRequiredInstanceExtensions(&count);
        if(!required||!count)throw std::runtime_error("Window system has no Vulkan surface extension");
        enabled.insert(enabled.end(),required,required+count);
#else
        throw std::runtime_error("Desktop support was not compiled");
#endif
    }
    const char* layer="VK_LAYER_KHRONOS_validation";
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&info;
    VkValidationFeatureEnableEXT sync=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT features{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT};
    if(debug){
        bool found=false;for(auto& l:layers)if(!std::strcmp(layer,l.layerName))found=true;
        if(!found)throw std::runtime_error("VK_LAYER_KHRONOS_validation not installed. Set VK_LAYER_PATH to its manifest directory.");
        if(!extension(ext,VK_EXT_DEBUG_UTILS_EXTENSION_NAME))throw std::runtime_error("Missing debug utils");
        ci.enabledLayerCount=1;ci.ppEnabledLayerNames=&layer;enabled.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        auto layerExt=list<VkExtensionProperties>([&](U* n,VkExtensionProperties* e){return vkEnumerateInstanceExtensionProperties(layer,n,e);});
        if(extension(layerExt,VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME)){
            enabled.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
            features.enabledValidationFeatureCount=1;features.pEnabledValidationFeatures=&sync;ci.pNext=&features;
        }
        validation=true;
    }
    ci.enabledExtensionCount=U(enabled.size());ci.ppEnabledExtensionNames=enabled.data();
    ASTRA_VK(vkCreateInstance(&ci,nullptr,&instance));volkLoadInstance(instance);
    if(debug){
        VkDebugUtilsMessengerCreateInfoEXT d{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        d.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        d.messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        d.pfnUserCallback=report;d.pUserData=this;
        ASTRA_VK(vkCreateDebugUtilsMessengerEXT(instance,&d,nullptr,&messenger));
    }
#ifdef ASTRA_DESKTOP
    if(window)ASTRA_VK(glfwCreateWindowSurface(instance,static_cast<GLFWwindow*>(window),nullptr,&surface));
#endif
    auto physical=list<VkPhysicalDevice>([&](U* n,VkPhysicalDevice* p){return vkEnumeratePhysicalDevices(instance,n,p);});
    for(auto device:physical){
        Adapter a;a.index=U(adapters.size());a.handle=device;a.inspect();adapters.push_back(a);adapters.back().accel.pNext=nullptr;
    }
}
Runtime::~Runtime(){
    if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);
    if(messenger)vkDestroyDebugUtilsMessengerEXT(instance,messenger,nullptr);
    if(instance)vkDestroyInstance(instance,nullptr);
}
void Adapter::inspect(){
    vkGetPhysicalDeviceProperties(handle,&props);
    auto ext=list<VkExtensionProperties>([&](U* n,VkExtensionProperties* x){return vkEnumerateDeviceExtensionProperties(handle,nullptr,n,x);});
    budget=extension(ext,VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);swapchain=extension(ext,VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    VkPhysicalDeviceMemoryProperties2 mem{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
    VkPhysicalDeviceMemoryBudgetPropertiesEXT b{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    if(budget)mem.pNext=&b;
    vkGetPhysicalDeviceMemoryProperties2(handle,&mem);memory=mem.memoryProperties;
    for(U i=0;i<memory.memoryHeapCount;++i)if(memory.memoryHeaps[i].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT){
        total+=memory.memoryHeaps[i].size;available+=budget?b.heapBudget[i]-std::min(b.heapBudget[i],b.heapUsage[i]):memory.memoryHeaps[i].size*3/4;
    }
    U n=0;vkGetPhysicalDeviceQueueFamilyProperties(handle,&n,nullptr);
    std::vector<VkQueueFamilyProperties> q(n);vkGetPhysicalDeviceQueueFamilyProperties(handle,&n,q.data());
    for(U i=0;i<n;++i)if(q[i].queueCount&&(q[i].queueFlags&VK_QUEUE_COMPUTE_BIT)){
        family=i;timestampBits=q[i].timestampValidBits;
        if(q[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)break;
    }
    if(family==none)reason="No compute queue";
    else if(props.apiVersion<VK_API_VERSION_1_3)reason="Needs Vulkan 1.3";
    else if(props.limits.maxPerStageDescriptorStorageBuffers<13||props.limits.maxDescriptorSetStorageBuffers<13)reason="Too few storage bindings";
    else if(props.limits.maxComputeWorkGroupInvocations<64||props.limits.maxComputeWorkGroupSize[0]<64)reason="Small compute workgroup limit";
    if(!reason.empty())return;
    for(auto name:{VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,VK_KHR_RAY_QUERY_EXTENSION_NAME,VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME}){
        if(!extension(ext,name)){reason=std::string("Missing ")+name;return;}
    }
    VkPhysicalDeviceRayQueryFeaturesKHR query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR as{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,&query};
    VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,&as};
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,&f12};
    VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,&f13};
    vkGetPhysicalDeviceFeatures2(handle,&features);
    accel.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    VkPhysicalDeviceProperties2 p{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,&accel};
    vkGetPhysicalDeviceProperties2(handle,&p);
    if(!query.rayQuery||!as.accelerationStructure||!f12.bufferDeviceAddress||!f13.synchronization2||!f13.maintenance4)
        reason="Missing ray query, AS, buffer addresses, synchronization2 or maintenance4 feature";
    else physicalRT=true;
}
void Context::init(const VulkanOptions& options){
    runtime.initialize(options.validation,options.window);
    int score=-1;
    for(auto& candidate:runtime.adapters){
        if(!candidate.physicalRT||(options.adapter>=0&&options.adapter!=int(candidate.index)))continue;
        if(runtime.surface){
            VkBool32 present=VK_FALSE;
            if(!candidate.swapchain)continue;
            ASTRA_VK(vkGetPhysicalDeviceSurfaceSupportKHR(candidate.handle,candidate.family,runtime.surface,&present));
            if(!present)continue;
        }
        int rating=(candidate.props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?10000:0)+int(candidate.available>>24);
        if(rating>score){adapter=candidate;score=rating;}
    }
    if(score<0)throw std::runtime_error("No suitable Vulkan ray-query adapter. Run devices for details.");
    allowance=std::min(adapter.total*3/5,adapter.available*2/3);
    if(allowance<(128ull<<20))throw std::runtime_error("Insufficient free GPU memory");
    std::vector<const char*> ext={VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,VK_KHR_RAY_QUERY_EXTENSION_NAME,VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME};
    if(runtime.surface)ext.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if(adapter.budget)ext.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    VkPhysicalDeviceRayQueryFeaturesKHR q{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};q.rayQuery=true;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR as{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,&q};as.accelerationStructure=true;
    VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,&as};f12.bufferDeviceAddress=true;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,&f12};f13.synchronization2=true;f13.maintenance4=true;
    float prio=1;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex=adapter.family;queueInfo.queueCount=1;queueInfo.pQueuePriorities=&prio;
    VkDeviceCreateInfo ci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,&f13};
    ci.queueCreateInfoCount=1;ci.pQueueCreateInfos=&queueInfo;ci.enabledExtensionCount=U(ext.size());ci.ppEnabledExtensionNames=ext.data();
    ASTRA_VK(vkCreateDevice(adapter.handle,&ci,nullptr,&dev));
    // Loader dispatch keeps device-specific function pointers valid across scene reloads.
    vkGetDeviceQueue(dev,adapter.family,0,&queue);
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};poolInfo.queueFamilyIndex=adapter.family;
    poolInfo.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    ASTRA_VK(vkCreateCommandPool(dev,&poolInfo,nullptr,&pool));
    VmaVulkanFunctions f{};f.vkGetDeviceProcAddr=vkGetDeviceProcAddr;f.vkGetInstanceProcAddr=vkGetInstanceProcAddr;
    VmaAllocatorCreateInfo ai{};ai.flags=VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
    if(adapter.budget)ai.flags|=VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;
    ai.instance=runtime.instance;ai.device=dev;ai.physicalDevice=adapter.handle;ai.vulkanApiVersion=VK_API_VERSION_1_3;ai.pVulkanFunctions=&f;
    ai.preferredLargeHeapBlockSize=32ull<<20;
    ASTRA_VK(vmaCreateAllocator(&ai,&allocator));
    VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    std::vector<unsigned char> blob;
    try{
        cachePath=std::filesystem::temp_directory_path()/("astra-vk-"+std::to_string(adapter.props.deviceID)+"-"+std::to_string(adapter.props.driverVersion)+".cache");
        if(!options.cold&&std::filesystem::is_regular_file(cachePath)){
            blob=readBytes(cachePath,32<<20);
            VkPipelineCacheHeaderVersionOne header{};
            if(blob.size()>=sizeof(header)){
                std::memcpy(&header,blob.data(),sizeof(header));
                if(header.headerSize==sizeof(header)&&header.headerVersion==VK_PIPELINE_CACHE_HEADER_VERSION_ONE&&
                   header.deviceID==adapter.props.deviceID&&header.vendorID==adapter.props.vendorID&&
                   !std::memcmp(header.pipelineCacheUUID,adapter.props.pipelineCacheUUID,VK_UUID_SIZE)){
                    pc.pInitialData=blob.data();pc.initialDataSize=blob.size();cacheLoaded=blob.size();
                }
            }
        }
    }catch(...){}
    auto result=vkCreatePipelineCache(dev,&pc,nullptr,&cache);
    if(result!=VK_SUCCESS&&pc.initialDataSize){pc.initialDataSize=0;pc.pInitialData=nullptr;cacheLoaded=0;result=vkCreatePipelineCache(dev,&pc,nullptr,&cache);}
    check(result,"create pipeline cache");
}
void Context::saveCache()noexcept{
    try{
        Size size=0;
        if(cache&&vkGetPipelineCacheData(dev,cache,&size,nullptr)==VK_SUCCESS&&size>0&&size<=(32ull<<20)&&!cachePath.empty()){
            std::vector<unsigned char> b(size);
            if(vkGetPipelineCacheData(dev,cache,&size,b.data())==VK_SUCCESS)binaryWrite(cachePath,b);
        }
    }catch(...){}
}
Context::~Context(){
    if(dev){
        if(cache){saveCache();vkDestroyPipelineCache(dev,cache,nullptr);}
        if(allocator)vmaDestroyAllocator(allocator);
        if(pool)vkDestroyCommandPool(dev,pool,nullptr);
        vkDestroyDevice(dev,nullptr);
    }
}
Bytes Context::resident()const{
    VmaTotalStatistics stats{};vmaCalculateStatistics(allocator,&stats);return stats.total.statistics.allocationBytes;
}
void Context::refreshAllowance(U frame){
    if(!adapter.budget)return;
    vmaSetCurrentFrameIndex(allocator,frame);
    std::array<VmaBudget,VK_MAX_MEMORY_HEAPS> budget{};
    vmaGetHeapBudgets(allocator,budget.data());
    Bytes free=0;
    for(U i=0;i<adapter.memory.memoryHeapCount;++i)
        if(adapter.memory.memoryHeaps[i].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT){
            auto& heap=budget[i];
            free+=heap.budget-std::min(heap.budget,heap.usage);
        }
    // Reuse already committed space. Charge the next growth against
    // current availability rather than only the startup snapshot.
    allowance=std::min(adapter.total*3/5,resident()+free*2/3);
}
void Context::ensure(Bytes requested)const{
    if(requested>allowance||resident()>allowance-requested)throw std::runtime_error("GPU memory safety budget exceeded");
}
VkCommandBuffer Context::command(){
    VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    a.commandPool=pool;a.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;a.commandBufferCount=1;
    VkCommandBuffer cmd;ASTRA_VK(vkAllocateCommandBuffers(dev,&a,&cmd));return cmd;
}
void begin(VkCommandBuffer cmd){
    VkCommandBufferBeginInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};info.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    ASTRA_VK(vkBeginCommandBuffer(cmd,&info));
}
void Context::submit(VkCommandBuffer cmd,VkFence fence){
    ASTRA_VK(vkEndCommandBuffer(cmd));
    VkCommandBufferSubmitInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};info.commandBuffer=cmd;
    VkSubmitInfo2 sub{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};sub.commandBufferInfoCount=1;sub.pCommandBufferInfos=&info;
    ASTRA_VK(vkQueueSubmit2(queue,1,&sub,fence));
}
void wait(Context& c,VkFence f){
    auto r=vkWaitForFences(c.dev,1,&f,VK_TRUE,15000000000ull);
    if(r==VK_TIMEOUT)vkQueueWaitIdle(c.queue);
    check(r,"wait frame");
}
void Context::immediate(const std::function<void(VkCommandBuffer)>& record){
    auto cmd=command();VkFence fence=VK_NULL_HANDLE;VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    try{ASTRA_VK(vkCreateFence(dev,&fi,nullptr,&fence));begin(cmd);record(cmd);submit(cmd,fence);wait(*this,fence);}
    catch(...){if(fence)vkDestroyFence(dev,fence,nullptr);vkFreeCommandBuffers(dev,pool,1,&cmd);throw;}
    vkDestroyFence(dev,fence,nullptr);vkFreeCommandBuffers(dev,pool,1,&cmd);
}
void barrier(VkCommandBuffer cmd,VkPipelineStageFlags2 from,VkAccessFlags2 src,VkPipelineStageFlags2 to,VkAccessFlags2 dst){
    VkMemoryBarrier2 mem{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};mem.srcStageMask=from;mem.srcAccessMask=src;mem.dstStageMask=to;mem.dstAccessMask=dst;
    VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};dep.memoryBarrierCount=1;dep.pMemoryBarriers=&mem;
    vkCmdPipelineBarrier2(cmd,&dep);
}
void Buffer::create(Context& ctx,Bytes bytes,VkBufferUsageFlags usage,Place place,Bytes alignment){
    reset();bytes=std::max<Bytes>(16,bytes);
    if((usage&VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)&&bytes>ctx.adapter.props.limits.maxStorageBufferRange)throw std::runtime_error("Storage buffer exceeds adapter limit");
    ctx.ensure(bytes);
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bi.size=bytes;bi.usage=usage;bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    VmaAllocationCreateInfo ai{};ai.usage=place==Place::Gpu?VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE:VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    if(place!=Place::Gpu){
        ai.flags=VMA_ALLOCATION_CREATE_MAPPED_BIT;
        ai.flags|=place==Place::Readback?VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT:VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
    }else ai.flags=VMA_ALLOCATION_CREATE_WITHIN_BUDGET_BIT;
    VmaAllocationInfo mapped{};ASTRA_VK(vmaCreateBufferWithAlignment(ctx.allocator,&bi,&ai,alignment,&buffer,&alloc,&mapped));
    context=&ctx;map=mapped.pMappedData;size=bytes;
    if(usage&addressUsage){
        VkBufferDeviceAddressInfo info{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};info.buffer=buffer;
        address=vkGetBufferDeviceAddress(ctx.dev,&info);if(address==0||address%alignment)throw std::runtime_error("Unexpected GPU address alignment");
    }
}
Buffer& Buffer::operator=(Buffer&& o)noexcept{
    if(this!=&o){
        reset();context=o.context;alloc=o.alloc;buffer=o.buffer;size=o.size;map=o.map;address=o.address;
        o.context=nullptr;o.alloc=VK_NULL_HANDLE;o.buffer=VK_NULL_HANDLE;o.map=nullptr;o.address=0;o.size=0;
    }return *this;
}
void Buffer::reset()noexcept{
    if(context&&buffer)vmaDestroyBuffer(context->allocator,buffer,alloc);
    context=nullptr;buffer=VK_NULL_HANDLE;alloc=VK_NULL_HANDLE;size=address=0;map=nullptr;
}
void Buffer::assign(const void* src,Bytes n,Bytes offset)const{
    if(!map||offset>size||n>size-offset)throw std::runtime_error("Staging write outside allocation");
    if(n)std::memcpy(static_cast<unsigned char*>(map)+offset,src,Size(n));
}
void Buffer::flush()const{ASTRA_VK(vmaFlushAllocation(context->allocator,alloc,0,VK_WHOLE_SIZE));}
void Buffer::invalidate()const{ASTRA_VK(vmaInvalidateAllocation(context->allocator,alloc,0,VK_WHOLE_SIZE));}
void Buffer::copy(VkCommandBuffer cmd,const Buffer& dest,Bytes n,Bytes start,Bytes target)const{
    if(!n)n=size-start;
    if(start>size||target>dest.size||n>size-start||n>dest.size-target)throw std::runtime_error("Buffer copy outside allocation");
    VkBufferCopy region{start,target,n};vkCmdCopyBuffer(cmd,buffer,dest.buffer,1,&region);
}
}
namespace astra {
void devices(std::ostream& out,bool debug){
    vk::Runtime runtime;runtime.initialize(debug);
    for(auto& a:runtime.adapters){
        auto& p=a.props;
        out<<"["<<a.index<<"] "<<p.deviceName<<" / Vulkan "<<VK_API_VERSION_MAJOR(p.apiVersion)<<"."<<VK_API_VERSION_MINOR(p.apiVersion)<<"."<<VK_API_VERSION_PATCH(p.apiVersion)
            <<" driver "<<p.driverVersion<<"\n  local memory "<<(a.total>>20)<<" MiB, available budget "<<(a.available>>20)<<" MiB"
            <<(a.budget?" via VK_EXT_memory_budget":" (estimated)")<<"\n  "<<(a.physicalRT?"Ray queries + acceleration structures + device addresses":a.reason)<<"\n";
    }
}
}
