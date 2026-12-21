#pragma once
#include "api.hpp"
#include <volk.h>
#include <vk_mem_alloc.h>
#include <string>
#include <cstring>
#include <functional>
namespace astra::vk {
using Bytes=VkDeviceSize;
constexpr auto compute=VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
constexpr auto accelStage=VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
constexpr auto transfer=VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
constexpr auto readAS=VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR;
constexpr auto writeAS=VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
constexpr auto readShader=VK_ACCESS_2_SHADER_READ_BIT;
constexpr auto writeShader=VK_ACCESS_2_SHADER_WRITE_BIT;
constexpr auto addressUsage=VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
inline Bytes alignUp(Bytes v,Bytes align){return (v+align-1)&~(align-1);}
void check(VkResult,const char*);
#define ASTRA_VK(cmd) ::astra::vk::check((cmd),#cmd)
void barrier(VkCommandBuffer,VkPipelineStageFlags2,VkAccessFlags2,VkPipelineStageFlags2,VkAccessFlags2);
struct Adapter {
    VkPhysicalDevice handle=VK_NULL_HANDLE;
    VkPhysicalDeviceProperties props{};
    VkPhysicalDeviceAccelerationStructurePropertiesKHR accel{};
    VkPhysicalDeviceMemoryProperties memory{};
    Bytes total=0,available=0;
    U family=none,index=0,timestampBits=0;
    bool budget=false,swapchain=false,physicalRT=false;
    std::string reason;
    void inspect();
};
class Runtime {
    VkDebugUtilsMessengerEXT messenger=VK_NULL_HANDLE;
public:
    VkInstance instance=VK_NULL_HANDLE;
    bool validation=false;
    std::vector<Adapter> adapters;
    std::atomic<U> errors=0;
    VkSurfaceKHR surface=VK_NULL_HANDLE;
    void initialize(bool debug,void* window=nullptr);
    Runtime()=default;
    Runtime(const Runtime&)=delete;
    ~Runtime();
};
struct Context {
    Runtime runtime;
    Adapter adapter;
    VkDevice dev=VK_NULL_HANDLE;
    VkQueue queue=VK_NULL_HANDLE;
    VkCommandPool pool=VK_NULL_HANDLE;
    VmaAllocator allocator=VK_NULL_HANDLE;
    VkPipelineCache cache=VK_NULL_HANDLE;
    std::filesystem::path cachePath;
    Bytes cacheLoaded=0,allowance=0;
    Context()=default;
    Context(const Context&)=delete;
    void init(const VulkanOptions&);
    void saveCache()noexcept;
    ~Context();
    VkCommandBuffer command();
    void submit(VkCommandBuffer,VkFence);
    void immediate(const std::function<void(VkCommandBuffer)>&);
    Bytes resident()const;
    void refreshAllowance(U frame);
    void ensure(Bytes needed)const;
};
void begin(VkCommandBuffer);
void wait(Context&,VkFence);
class Buffer {
    Context* context=nullptr;
    VmaAllocation alloc=VK_NULL_HANDLE;
public:
    VkBuffer buffer=VK_NULL_HANDLE;
    Bytes size=0;
    void* map=nullptr;
    VkDeviceAddress address=0;
    Buffer()=default;
    Buffer(const Buffer&)=delete;
    Buffer& operator=(const Buffer&)=delete;
    Buffer(Buffer&& other)noexcept{*this=std::move(other);}
    Buffer& operator=(Buffer&&)noexcept;
    ~Buffer(){reset();}
    enum class Place {Gpu,Upload,Readback};
    void create(Context&,Bytes,VkBufferUsageFlags,Place place=Place::Gpu,Bytes alignment=16);
    void reset()noexcept;
    void flush()const;
    void invalidate()const;
    VkDescriptorBufferInfo binding()const{return {buffer,0,size};}
    void copy(VkCommandBuffer,const Buffer& to,Bytes bytes=0,Bytes srcOffset=0,Bytes destOffset=0)const;
    void assign(const void* src,Bytes n,Bytes offset=0)const;
};
}
