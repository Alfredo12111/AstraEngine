#pragma once
#include "app.hpp"
#include <map>
namespace astra {
struct Listing {
    std::string id,title,subtitle,description,entry,wallpaper;
    fs::path thumbnail;
    int seconds;
};
std::vector<Listing> catalogue(const fs::path& resources);
Grid readGrid(const fs::path& file,Options& options,Atlas& atlas);
std::string libraryKey(const Options&);
std::string nextPath(const Scene&,const Options&,int direction);
bool watchPassage(Options&,Session&,Navigation&);
void changeView(Options&,Session&,Navigation&,const std::string&);
Options openScene(const Options& current,const std::string& name);
// One editable checkpoint per visited library item. Geometry, renderer,
// presentation surfaces and acceleration structures are never retained here.
struct Visit {
    Options options;
    Navigation camera;
    std::optional<State> state;
};
class Shelf {
    std::map<std::string,std::shared_ptr<Visit>> visits;
public:
    void store(const Options&,const Navigation&,const Scene* edited);
    std::shared_ptr<const Visit> get(const std::string&)const;
};
}
