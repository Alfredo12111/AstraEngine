#include "library.hpp"
#include "engine/scene/json_tools.hpp"
namespace astra {
using namespace format;
std::vector<Listing> catalogue(const fs::path& resources){
    auto root=resources/"assets/library";
    auto json=parse(load(root/"index.json",1<<18),"scene library");
    keys(json,"",{"format","version","scenes"});
    require(string(json,"format","","",true)=="astra.library"&&integer(json,"version",0,"",1,1)==1,
            "/","expected astra.library version 1");
    std::vector<Listing> items;
    std::unordered_set<std::string> ids;
    for(auto& row:array(json,"scenes",48)){
        std::string at="/scenes/"+std::to_string(items.size());
        keys(row,at,{"id","title","subtitle","description","entry","wallpaper","thumbnail","seconds","highlights","license","author","revision"});
        for(const auto& view:array(row,"highlights",12,at+"/"))
            require(view.is_string()&&!view.get_ref<const std::string&>().empty()&&view.get_ref<const std::string&>().size()<=96,
                    at+"/highlights","expected a list of camera identifiers");
        auto field=[&](const char* k){return string(row,k,"",at,true);};
        Listing item{field("id"),field("title"),field("subtitle"),field("description"),
                     field("entry"),field("wallpaper"),asPath(field("thumbnail")),integer(row,"seconds",60,at,1,3600)};
        require(!item.id.empty()&&item.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")==std::string::npos&&
                ids.insert(item.id).second,at+"/id","expected unique scene name");
        require(!item.thumbnail.has_parent_path()&&item.thumbnail.extension()==".json",at+"/thumbnail","expected a local grid name");
        item.thumbnail=root/item.thumbnail;
        items.push_back(std::move(item));
    }
    require(!items.empty(),"/scenes","no installed scenes");return items;
}
std::string libraryKey(const Options& o){
    if(o.scene=="orbital"||o.scene=="meridian")return "orbital-megastructure";
    return o.scene;
}
Options openScene(const Options& source,const std::string& name){
    Options next=source;
    // Hardware, output dimensions, pacing and tracing budget are global.
    // The previous scene's camera, illumination and ink are local to it.
    Options initial;
    next.stars.reset();next.motion.reset();
    next.eye.reset();next.target.reset();next.up.reset();next.sun.reset();
    next.time=0;next.fov=next.ortho=0;next.loop=false;next.loopHistory=initial.loopHistory;next.tour=true;
    next.ramp=initial.ramp;next.weight=initial.weight;next.dense=false;next.tight=false;
    next.settings.ascii=initial.settings.ascii;
    next.settings.ascii.mapping=source.settings.ascii.mapping;
    next.settings.ascii.uniformInk=source.settings.ascii.uniformInk;
    next.settings.skyScale=initial.settings.skyScale;next.settings.sunScale=initial.settings.sunScale;
    selectScene(next,name);
    if(next.device!=source.device)throw std::runtime_error("Use the CLI to change the render backend.");
    automaticPitch(next,next.width,next.height);
    Atlas check;next.makeAtlas(check);
    return next;
}
std::string nextPath(const Scene& scene,const Options& o,int direction){
    const auto& view=scene.path(o.preset);
    auto index=&view-scene.paths.data(),count=std::ptrdiff_t(scene.paths.size());
    return scene.paths[Size((index+count+direction)%count)].id;
}
void changeView(Options& o,Session& session,Navigation& camera,const std::string& id){
    o.preset=id;o.eye.reset();o.target.reset();o.up.reset();
    o.fov=o.ortho=0;o.time=0;
    session.loopSeconds=o.duration>0?float(o.duration):session.data.path(id).seconds;
    camera=Navigation(session.data,o);session.cut=true;
}
bool watchPassage(Options& o,Session& session,Navigation& camera){
    auto& world=session.data;
    if(!world.climate.enabled||!world.climate.traffic||world.speed<=0)return false;
    const auto& views=world.paths;
    auto shot=std::find_if(views.begin(),views.end(),[](auto& path){return path.id=="passing";});
    // A static wide view sees the actual crossing. Skip the reference-frame
    // inspection poses and any undersized loop with traffic suppressed.
    o.loop=false;o.paused=false;
    changeView(o,session,camera,(shot==views.end()?views.front():*shot).id);
    camera.time=camera.travel=33.5/double(world.speed);
    camera.update(world,o,0);
    return true;
}
void Shelf::store(const Options& options,const Navigation& camera,const Scene* edits){
    auto point=std::make_shared<Visit>(Visit{options,camera,{}});
    if(edits)point->state.emplace(*edits);
    visits.insert_or_assign(libraryKey(options),std::move(point));
}
std::shared_ptr<const Visit> Shelf::get(const std::string& id)const{
    auto it=visits.find(id);
    return it==visits.end()?nullptr:it->second;
}
}
