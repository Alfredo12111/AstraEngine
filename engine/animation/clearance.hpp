#pragma once
#include "engine/scene/world.hpp"
namespace astra {
struct Clearance {
    std::string path;
    int samples=0;
    float distance=0;
    float phase=0;
    U object=none;
};
std::vector<Clearance> clearances(const Scene&,int steps,float radius,std::stop_token stop={});
}
