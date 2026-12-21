#pragma once
#include "context.hpp"
namespace astra::vk {
class Display {
    struct Slot {
        VkCommandBuffer cmd=VK_NULL_HANDLE;
        VkSemaphore acquired=VK_NULL_HANDLE;
        VkFence fence=VK_NULL_HANDLE;
        VkDescriptorSet set=VK_NULL_HANDLE;
        Buffer input,alpha,canvas,proof;
        std::uint64_t atlasID=0;
    };
    Context& c;
    std::array<Slot,2> frames;
    U next=0;
    VkSwapchainKHR chain=VK_NULL_HANDLE;
    VkDescriptorSetLayout bindings=VK_NULL_HANDLE;
    VkDescriptorPool pool=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    VkPipeline pipeline=VK_NULL_HANDLE;
    VkExtent2D size{};
    std::vector<VkImage> images;
    std::vector<VkSemaphore> drawn;
    bool rebuild=true,bgra=true,readable=false;
    void release();
    bool resize(U,U);
    void update(Slot&,const Grid&,const Atlas&,bool);
    void record(Slot&,U,const Grid&,const Atlas&,bool);
public:
    explicit Display(Context& context):c(context){}
    Display(const Display&)=delete;
    ~Display();
    void initialize(const VulkanOptions&);
    bool show(const Grid&,const Atlas&,int,int,bool);
};
}
