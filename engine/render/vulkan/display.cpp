#include "display.hpp"
#include <iostream>
namespace astra::vk {
namespace {
constexpr auto storage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
void transition(VkCommandBuffer cmd,VkImage image,VkImageLayout oldLayout,VkImageLayout newLayout){
    VkImageMemoryBarrier2 imageBarrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    imageBarrier.oldLayout=oldLayout;imageBarrier.newLayout=newLayout;
    imageBarrier.srcQueueFamilyIndex=imageBarrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    imageBarrier.image=image;imageBarrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    imageBarrier.srcStageMask=transfer;
    if(oldLayout!=VK_IMAGE_LAYOUT_UNDEFINED)imageBarrier.srcAccessMask=oldLayout==VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL?
        VK_ACCESS_2_TRANSFER_WRITE_BIT:VK_ACCESS_2_TRANSFER_READ_BIT;
    if(newLayout!=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR){
        imageBarrier.dstStageMask=transfer;
        imageBarrier.dstAccessMask=newLayout==VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL?VK_ACCESS_2_TRANSFER_WRITE_BIT:VK_ACCESS_2_TRANSFER_READ_BIT;
    }
    VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};dep.imageMemoryBarrierCount=1;dep.pImageMemoryBarriers=&imageBarrier;
    vkCmdPipelineBarrier2(cmd,&dep);
}
}
void Display::initialize(const VulkanOptions& options){
    std::array<VkDescriptorSetLayoutBinding,3> binds{};
    for(U i=0;i<binds.size();++i)binds[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    info.bindingCount=U(binds.size());info.pBindings=binds.data();
    ASTRA_VK(vkCreateDescriptorSetLayout(c.dev,&info,nullptr,&bindings));
    VkDescriptorPoolSize sizes{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,U(frames.size()*3)};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets=U(frames.size());poolInfo.poolSizeCount=1;poolInfo.pPoolSizes=&sizes;
    ASTRA_VK(vkCreateDescriptorPool(c.dev,&poolInfo,nullptr,&pool));
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,2*sizeof(U4)};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount=1;li.pSetLayouts=&bindings;li.pushConstantRangeCount=1;li.pPushConstantRanges=&range;
    ASTRA_VK(vkCreatePipelineLayout(c.dev,&li,nullptr,&layout));
    auto bytes=readBytes(options.shaderDirectory/"glyph.spv",1<<20);
    if(bytes.size()<20||bytes.size()%4)throw std::runtime_error("Malformed glyph shader");
    std::vector<U> words(bytes.size()/4);std::memcpy(words.data(),bytes.data(),bytes.size());
    VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    mi.codeSize=bytes.size();mi.pCode=words.data();
    VkShaderModule mod=VK_NULL_HANDLE;ASTRA_VK(vkCreateShaderModule(c.dev,&mi,nullptr,&mod));
    VkComputePipelineCreateInfo create{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    create.layout=layout;create.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    create.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;create.stage.pName="main";create.stage.module=mod;
    auto status=vkCreateComputePipelines(c.dev,c.cache,1,&create,nullptr,&pipeline);
    vkDestroyShaderModule(c.dev,mod,nullptr);check(status,"glyph pipeline");
    for(auto& f:frames){
        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};fenceInfo.flags=VK_FENCE_CREATE_SIGNALED_BIT;
        ASTRA_VK(vkCreateFence(c.dev,&fenceInfo,nullptr,&f.fence));
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        ASTRA_VK(vkCreateSemaphore(c.dev,&si,nullptr,&f.acquired));
        f.cmd=c.command();
        VkDescriptorSetAllocateInfo sets{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        sets.descriptorPool=pool;sets.descriptorSetCount=1;sets.pSetLayouts=&bindings;
        ASTRA_VK(vkAllocateDescriptorSets(c.dev,&sets,&f.set));
    }
}
void Display::release(){
    for(auto h:drawn)if(h)vkDestroySemaphore(c.dev,h,nullptr);
    images.clear();drawn.clear();
    if(chain)vkDestroySwapchainKHR(c.dev,chain,nullptr);chain=VK_NULL_HANDLE;
}
Display::~Display(){
    vkQueueWaitIdle(c.queue);
    release();
    for(auto& f:frames){
        if(f.acquired)vkDestroySemaphore(c.dev,f.acquired,nullptr);
        if(f.fence)vkDestroyFence(c.dev,f.fence,nullptr);
    }
    if(pipeline)vkDestroyPipeline(c.dev,pipeline,nullptr);
    if(layout)vkDestroyPipelineLayout(c.dev,layout,nullptr);
    if(pool)vkDestroyDescriptorPool(c.dev,pool,nullptr);
    if(bindings)vkDestroyDescriptorSetLayout(c.dev,bindings,nullptr);
}
bool Display::resize(U w,U h){
    if(!w||!h)return false;
    auto physical=c.adapter.handle;auto surface=c.runtime.surface;
    VkSurfaceCapabilitiesKHR caps{};
    ASTRA_VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps));
    if(!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))throw std::runtime_error("Surface lacks transfer destination usage");
    size=caps.currentExtent;
    if(size.width==none)size={std::clamp(w,caps.minImageExtent.width,caps.maxImageExtent.width),
                             std::clamp(h,caps.minImageExtent.height,caps.maxImageExtent.height)};
    if(!size.width||!size.height)return false;
    U count=0;ASTRA_VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&count,nullptr));
    std::vector<VkSurfaceFormatKHR> available(count);
    ASTRA_VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&count,available.data()));
    auto target=std::find_if(available.begin(),available.end(),[](auto& item){
        return (item.format==VK_FORMAT_B8G8R8A8_UNORM||item.format==VK_FORMAT_R8G8B8A8_UNORM||
                item.format==VK_FORMAT_B8G8R8A8_SRGB||item.format==VK_FORMAT_R8G8B8A8_SRGB)&&
               item.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    });
    if(target==available.end())throw std::runtime_error("Surface needs an 8-bit RGBA or BGRA SRGB format");
    bgra=target->format==VK_FORMAT_B8G8R8A8_UNORM||target->format==VK_FORMAT_B8G8R8A8_SRGB;
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface=surface;ci.imageFormat=target->format;ci.imageColorSpace=target->colorSpace;
    ci.imageExtent=size;ci.imageArrayLayers=1;ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    readable=(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)!=0;
    if(readable)ci.imageUsage|=VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.preTransform=caps.currentTransform;
    ci.minImageCount=caps.minImageCount+1;if(caps.maxImageCount)ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
    ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if(!(caps.supportedCompositeAlpha&ci.compositeAlpha))
        ci.compositeAlpha=VkCompositeAlphaFlagBitsKHR(caps.supportedCompositeAlpha&(~caps.supportedCompositeAlpha+1));
    if(chain)ASTRA_VK(vkQueueWaitIdle(c.queue)); // resize only
    ci.oldSwapchain=chain;
    VkSwapchainKHR fresh=VK_NULL_HANDLE;
    ASTRA_VK(vkCreateSwapchainKHR(c.dev,&ci,nullptr,&fresh));
    release();chain=fresh;
    ASTRA_VK(vkGetSwapchainImagesKHR(c.dev,chain,&count,nullptr));images.resize(count);drawn.resize(count,VK_NULL_HANDLE);
    ASTRA_VK(vkGetSwapchainImagesKHR(c.dev,chain,&count,images.data()));
    VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    // Present wait semaphores belong to images. Reacquisition guarantees
    // the presentation engine has released the previous signal.
    for(auto& hnd:drawn)ASTRA_VK(vkCreateSemaphore(c.dev,&si,nullptr,&hnd));
    rebuild=false;return true;
}
void Display::update(Slot& f,const Grid& grid,const Atlas& font,bool diagnostics){
    Bytes n=grid.cells.size()*sizeof(Cell),canvas=Bytes(size.width)*size.height*4;
    if(f.input.size<n)f.input.create(c,alignUp(n,4096),storage,Buffer::Place::Upload);
    f.input.assign(grid.cells.data(),n);f.input.flush();
    auto signature=font.signature();
    if(!f.alpha.size||signature!=f.atlasID){
        if(f.alpha.size<font.alpha.size())f.alpha.create(c,alignUp(font.alpha.size(),4),storage,Buffer::Place::Upload);
        f.alpha.assign(font.alpha.data(),font.alpha.size());f.alpha.flush();f.atlasID=signature;
    }
    if(f.canvas.size<canvas)f.canvas.create(c,canvas,storage|VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if(diagnostics&&f.proof.size<canvas)f.proof.create(c,canvas,VK_BUFFER_USAGE_TRANSFER_DST_BIT,Buffer::Place::Readback);
    VkDescriptorBufferInfo list[]{f.input.binding(),f.alpha.binding(),f.canvas.binding()};
    std::array<VkWriteDescriptorSet,3> w{};
    for(U i=0;i<3;++i){
        auto& e=w[i];e.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;e.dstSet=f.set;e.dstBinding=i;
        e.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;e.descriptorCount=1;e.pBufferInfo=&list[i];
    }
    vkUpdateDescriptorSets(c.dev,3,w.data(),0,nullptr);
}
void Display::record(Slot& f,U id,const Grid& grid,const Atlas& font,bool diagnostics){
    auto cmd=f.cmd;ASTRA_VK(vkResetCommandBuffer(cmd,0));begin(cmd);
    U w=size.width,h=size.height;
    std::array<U4,2> params{U4{w,h,U(grid.cols),U(grid.rows)},U4{U(font.width),U(font.height),bgra?1u:0u,0}};
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&f.set,0,nullptr);
    vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(params),params.data());
    vkCmdDispatch(cmd,(w+7)/8,(h+7)/8,1);
    barrier(cmd,compute,writeShader,transfer,VK_ACCESS_2_TRANSFER_READ_BIT);
    auto image=images[id];auto dest=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    transition(cmd,image,VK_IMAGE_LAYOUT_UNDEFINED,dest);
    VkBufferImageCopy copy{};copy.imageExtent={w,h,1};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    vkCmdCopyBufferToImage(cmd,f.canvas.buffer,image,dest,1,&copy);
    if(diagnostics){
        if(readable){
            transition(cmd,image,dest,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);dest=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            vkCmdCopyImageToBuffer(cmd,image,dest,f.proof.buffer,1,&copy);
        }else f.canvas.copy(cmd,f.proof,Bytes(w)*h*4);
        barrier(cmd,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    }
    transition(cmd,image,dest,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    ASTRA_VK(vkEndCommandBuffer(cmd));
    VkCommandBufferSubmitInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};info.commandBuffer=cmd;
    VkSemaphoreSubmitInfo start{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO},end{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    start.semaphore=f.acquired;start.stageMask=transfer;end.semaphore=drawn[id];end.stageMask=VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 sub{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};sub.commandBufferInfoCount=1;sub.pCommandBufferInfos=&info;
    sub.waitSemaphoreInfoCount=1;sub.pWaitSemaphoreInfos=&start;sub.signalSemaphoreInfoCount=1;sub.pSignalSemaphoreInfos=&end;
    ASTRA_VK(vkResetFences(c.dev,1,&f.fence));ASTRA_VK(vkQueueSubmit2(c.queue,1,&sub,f.fence));
}
bool Display::show(const Grid& grid,const Atlas& font,int width,int height,bool diagnostics){
    if(width<1||height<1)return false;
    if((rebuild||size.width!=U(width)||size.height!=U(height))&&!resize(U(width),U(height)))return false;
    auto& f=frames[next];wait(c,f.fence);
    U id=0;
    auto result=vkAcquireNextImageKHR(c.dev,chain,100000000ull,f.acquired,VK_NULL_HANDLE,&id);
    if(result==VK_ERROR_OUT_OF_DATE_KHR){rebuild=true;return false;}
    if(result==VK_TIMEOUT||result==VK_NOT_READY)return false;
    if(result==VK_SUBOPTIMAL_KHR)rebuild=true;else check(result,"acquire desktop image");
    update(f,grid,font,diagnostics);record(f,id,grid,font,diagnostics);
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.swapchainCount=1;present.pSwapchains=&chain;present.pImageIndices=&id;
    present.waitSemaphoreCount=1;present.pWaitSemaphores=&drawn[id];
    result=vkQueuePresentKHR(c.queue,&present);
    next=(next+1)%frames.size();
    if(result==VK_SUBOPTIMAL_KHR||result==VK_ERROR_OUT_OF_DATE_KHR)rebuild=true;
    else check(result,"present desktop image");
    if(diagnostics&&size.width==U(width)&&size.height==U(height)){
        wait(c,f.fence);f.proof.invalidate();
        auto ref=raster(grid,font,width,height);
        auto* p=static_cast<const unsigned char*>(f.proof.map);
        Size different=0;
        for(Size i=0;i<ref.size()/3;++i)for(int j=0;j<3;++j)
            different+=ref[3*i+j]!=p[4*i+(bgra?2-j:j)];
        std::cerr<<(readable?"Vulkan swapchain":"Vulkan transfer buffer")<<" vs. atlas at "<<width<<"x"<<height<<": "<<different<<" unequal channels\n";
        if(different)throw std::runtime_error("Non-glyph desktop pixels");
    }
    if(c.runtime.errors)throw std::runtime_error("Vulkan validation failed during presentation");
    return result!=VK_ERROR_OUT_OF_DATE_KHR;
}
}
