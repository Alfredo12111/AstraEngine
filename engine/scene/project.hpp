#pragma once
#include "engine/scene/world.hpp"
#include <filesystem>
namespace astra {
// Editable source and a compact checkpoint of mutable state. Mesh storage
// stays immutable and is never copied by undo, bookmarks or inspector saves.
struct Project {
    std::filesystem::path origin;
    std::string source;
    std::string base="orbital-megastructure";
};
struct State {
    std::vector<Group> groups;
    std::vector<Object> objects;
    std::vector<Light> lights;
    std::vector<Material> materials;
    std::vector<Path> paths;
    V sky;
    float stars=0,speed=1;
    Climate climate;
    Hydrology hydrology;
    explicit State(const Scene&);
    void restore(Scene&)const;
};
Project readProject(const std::filesystem::path&,Generator&);
Scene compileProject(const Project&,const Generator&,std::stop_token={});
std::string serializeProject(const Project&,const Generator&,const Scene&,const State&,
                             const std::filesystem::path& destination,std::string settings);
}
