#pragma once
#include "engine/render/render.hpp"
#include <iosfwd>
namespace astra {
struct VulkanOptions {
    std::filesystem::path shaderDirectory;
    bool validation=false;
    int adapter=-1;
    unsigned queueDepth=3;
    void* window=nullptr; // GLFWwindow for native Vulkan presentation, null for headless
    bool cold=false;
};
void devices(std::ostream&,bool validate=false);
std::unique_ptr<Renderer> vulkan(const Scene&,const VulkanOptions&);
}
