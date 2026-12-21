#pragma once
#include "engine/scene/world.hpp"
#include <filesystem>

namespace astra {
struct Part { U mesh;M local{}; std::string name; };
struct Model { std::vector<Part> parts; };
Model importModel(Scene&,const std::filesystem::path&,std::string label,std::stop_token={});
void addOverview(Scene&,std::string id="overview");
Scene standalone(const std::filesystem::path&,std::stop_token={});
}
