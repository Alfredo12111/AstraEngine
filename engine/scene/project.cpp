#include "engine/core/path.hpp"
#include "project.hpp"
#include "hydrology_format.hpp"
#include "engine/assets/import.hpp"
#include "engine/geometry/builder.hpp"
#include <mutex>
#include <unordered_map>

namespace astra {
using namespace format;
namespace {
using Ids=std::unordered_map<std::string,U>;
constexpr std::string_view kinds[]={"sun","point","spot","disk"};
std::string idOf(const J& v,const std::string& at){return string(v,"id","",at,true);}
void insert(Ids& map,const std::string& id,U pos,const std::string& at){
    require(map.emplace(id,pos).second,at+"/id","duplicate identifier "+id);
}
U lookup(const Ids& map,const std::string& key,std::string at,U fallback=none){
    if(key.empty())return fallback;
    auto it=map.find(key);require(it!=map.end(),at,"no such id '"+key+"'");return it->second;
}
template<class Fn>void each(const J& j,const char* name,Size max,Fn&& build){
    auto& items=array(j,name,max);
    for(Size i=0;i<items.size();++i){
        auto at="/"+std::string(name)+"/"+std::to_string(i);auto& item=items[i];
        require(item.is_object(),at,"expected object");build(item,at);
    }
}
Motion movement(const J& group,const std::string& at){
    Motion m;
    if(!group.contains("animation"))return m;
    const J& j=group.at("animation");std::string w=at+"/animation";
    keys(j,w,{"axis","degreesPerSecond","swingDegrees","offset","cyclesPerMinute","travel","loopTurns","loopSwingDegrees","seconds","keyframes"});
    m.axis=vec(j,"axis",m.axis,w);require(len2(m.axis)>1.e-9f,w+"/axis","nonzero axis required");
    m.radiansPerSecond=radians(num(j,"degreesPerSecond",0,w,-3600,3600));m.sway=radians(num(j,"swingDegrees",0,w));
    m.offset=num(j,"offset",0,w,-100,100);m.cycles=num(j,"cyclesPerMinute",1,w,0,3600);
    m.travel=vec(j,"travel",{},w);m.loopTurns=integer(j,"loopTurns",0,w,-30,30);
    m.loopSwing=radians(num(j,"loopSwingDegrees",0,w,-3600,3600));m.duration=num(j,"seconds",60,w,.02f,86400);
    for(const auto& key:array(j,"keyframes",1024,w+"/")){
        auto path=w+"/keyframes/"+std::to_string(m.track.size());
        keys(key,path,{"phase","translation","rotation","scale"});
        float t=num(key,"phase",-1,path,0,1);
        require(t>=0&&t<1&&(m.track.empty()||m.track.back().phase<t),path+"/phase","strictly increasing, in [0,1)");
        m.track.push_back({t,vec(key,"translation",{},path),vec(key,"rotation",{},path)*(pi/180),vec(key,"scale",V(1),path,.0001f,10000)});
    }
    return m;
}
Material material(const J& j,Material value,const std::string& at){
    keys(j,at,{"id","albedo","metallic","roughness","emission","variation","finish","transmission","ior"});
    value.finish=Finish(integer(j,"finish",int(value.finish),at,0,int(Finish::Runoff)));
    value.transmission=num(j,"transmission",value.transmission,at,0,1);
    value.ior=num(j,"ior",value.ior,at,1,10);
    value.albedo=vec(j,"albedo",value.albedo,at,0,1);value.metal=num(j,"metallic",value.metal,at,0,1);
    value.roughness=num(j,"roughness",value.roughness,at,.025f,1);
    value.emission=vec(j,"emission",value.emission,at,0,1.e5f);value.variation=num(j,"variation",value.variation,at,0,1);
    return value;
}
J materialJson(const Material& m){
    return {{"id",m.name},{"albedo",vector(m.albedo)},{"emission",vector(m.emission)},{"metallic",m.metal},{"roughness",m.roughness},{"variation",m.variation},{"finish",U(m.finish)},
            {"transmission",m.transmission},{"ior",m.ior}};
}
Light light(const J& j,Light l,const Ids& groups,const Ids& objects,const std::string& at){
    keys(j,at,{"id","type","power","position","direction","radius","inner","outer","parent","emitter"});
    auto type=string(j,"type",std::string(kinds[U(l.kind)]),at);
    auto entry=std::find(std::begin(kinds),std::end(kinds),type);
    require(entry!=std::end(kinds),at+"/type","use sun, point, spot or disk");
    l.kind=LightKind(entry-std::begin(kinds));l.position=vec(j,"position",l.position,at);
    l.direction=vec(j,"direction",l.direction,at);l.power=vec(j,"power",l.power,at,0,1.e10f);
    l.radius=num(j,"radius",l.radius,at,0,1.e5f);l.inner=num(j,"inner",l.inner,at,-1,1);l.outer=num(j,"outer",l.outer,at,-1,1);
    require(l.kind!=LightKind::Disk||l.radius>0,at+"/radius","disk requires positive radius");
    require(l.kind!=LightKind::Spot||l.inner>l.outer,at,"inner must be greater than outer (cosines)");
    require(len2(l.direction)>.00001f,at+"/direction","direction is zero");
    l.parent=lookup(groups,string(j,"parent","",at),at+"/parent",l.parent);
    l.emitter=lookup(objects,string(j,"emitter","",at),at+"/emitter",l.emitter);
    return l;
}
J lightJson(const Scene& s,const Light& l){
    J v={{"id",l.name},{"type",kinds[U(l.kind)]},{"power",vector(l.power)},{"position",vector(l.position)},
         {"direction",vector(l.direction)},{"radius",l.radius},{"inner",l.inner},{"outer",l.outer},{"parent",s.groups.at(l.parent).id}};
    if(l.emitter!=none)v["emitter"]=s.objects.at(l.emitter).id;
    return v;
}
Camera fromCamera(const J& j,const std::string& at,const Ids& groups){
    keys(j,at,{"eye","target","up","fov","ortho","id","title","follow"});
    require(j.contains("eye")&&j.contains("target"),at,"expected eye and target");
    Camera c{vec(j,"eye",{},at),vec(j,"target",{},at),vec(j,"up",{0,1,0},at),num(j,"fov",55,at,2,165),num(j,"ortho",0,at,0,1.e6f)};
    c.inspection=lookup(groups,string(j,"follow","",at),at+"/follow");
    require(len2(c.target-c.eye)>1.e-10f&&len2(cross(c.target-c.eye,c.up))>1.e-10f,at,"degenerate look direction");
    return c;
}
J cameraJson(const Camera& c,const Scene& s){
    J data={{"eye",vector(c.eye)},{"target",vector(c.target)},{"up",vector(c.up)},{"fov",c.fov},{"ortho",c.ortho}};
    if(c.inspection!=none)data["follow"]=s.groups.at(c.inspection).id;
    return data;
}
U primitive(Scene& s,const J& j,const std::string& id,const std::string& at,U mat){
    auto kind=string(j,"type","",at,true);
    Builder b(id);
    auto dims=vec(j,"size",V(1),at,.0001f,1.e5f);
    float r=num(j,"radius",1,at,.0001f,100000);
    int sides=integer(j,"segments",32,at,3,512);
    auto a=vec(j,"a",{0,0,-.5f},at),c=vec(j,"b",{0,0,.5f},at);
    float width=num(j,"width",.1f,at,.0001f,1.e5f);
    float thickness=num(j,"depth",.1f,at,.0001f,1.e5f);
    float begin=radians(num(j,"start",0,at)),end=radians(num(j,"end",360,at));
    if(kind=="box")b.box({},dims,mat);
    else if(kind=="sphere")b.ball({},r,mat,sides,std::max(3,sides/2));
    else if(kind=="torus")b.torus(r,width,mat,sides,12,{},begin,end);
    else if(kind=="arc")b.arc(r-width,r,-.5f*thickness,.5f*thickness,begin,end,mat,sides);
    else if(kind=="hex")b.hex({},r,width,thickness,mat);
    else if(kind=="beam")b.beam(a,c,width,thickness,mat);
    else if(kind=="tube"||kind=="cylinder")b.tube(a,c,r,mat,sides);
    else if(kind=="cone")b.cone(a,c,r,num(j,"tip",0,at,0,1.e5f),mat,sides);
    else if(kind=="pipe"){
        std::vector<V> points;
        for(auto& v:array(j,"path",1024,at+"/"))points.push_back(vec(J{{"point",v}},"point",{},at));
        b.sweep(points,r,mat,sides);
    }else throw std::runtime_error(at+"/type: unknown primitive "+kind);
    return s.asset(b.take());
}
void environment(const J& j,Scene& s){
    keys(j,"/environment",{"sky","stars","speed","weather","hydrology"});
    if(j.contains("hydrology"))readHydrology(j.at("hydrology"),s.hydrology);
    if(j.contains("weather")){
        const auto& w=j.at("weather");std::string at="/environment/weather";
        keys(w,at,{"fog","snow","wind","visibility","daylight","tracking","traffic","beacons","vegetation","interval","cloudBase","steps"});
        auto& c=s.climate;c.enabled=true;
        c.fog=num(w,"fog",c.fog,at,0,4);c.snow=num(w,"snow",c.snow,at,0,4);c.wind=num(w,"wind",c.wind,at,0,4);
        c.visibility=num(w,"visibility",c.visibility,at,60,5000);c.daylight=num(w,"daylight",c.daylight,at,.05f,1.5f);
        c.interval=num(w,"interval",c.interval,at,60,3600);c.cloudBase=num(w,"cloudBase",c.cloudBase,at,60,1500);
        c.tracking=boolean(w,"tracking",c.tracking,at);c.traffic=boolean(w,"traffic",c.traffic,at);
        c.beacons=boolean(w,"beacons",c.beacons,at);c.vegetation=boolean(w,"vegetation",c.vegetation,at);
        c.steps=integer(w,"steps",c.steps,at,3,48);
    }
    s.sky=vec(j,"sky",s.sky,"/environment",0,100);s.stars=num(j,"stars",s.stars,"/environment",0,3);
    s.speed=num(j,"speed",s.speed,"/environment",0,20);
}
Scene cachedOrbital(const Generator& g,std::stop_token stop){
    // Immutable templates only, never retain the editor's mutable scene.
    struct Cached {std::string fingerprint;std::shared_ptr<const Scene> scene;};
    static std::mutex lock;
    static std::vector<Cached> cache;
    std::string key=J::array({"meridian-7",g.seed,g.detail,g.rings,g.sectors,g.lattice,g.scale,g.lights,g.speed}).dump();
    std::shared_ptr<const Scene> found;
    {
        std::lock_guard guard(lock);
        for(auto& entry:cache)if(entry.fingerprint==key){found=entry.scene;break;}
    }
    if(found)return *found;
    auto scene=orbital(g,stop);
    if(scene.bytes()<(48ull<<20)&&!stop.stop_requested()){
        std::lock_guard guard(lock);
        if(cache.size()>=2)cache.erase(cache.begin());
        cache.push_back({key,std::make_shared<Scene>(scene)});
    }
    return scene;
}
}

State::State(const Scene& s):groups(s.groups),objects(s.objects),lights(s.lights),materials(s.materials),paths(s.paths),sky(s.sky),stars(s.stars),speed(s.speed),climate(s.climate),hydrology(s.hydrology){}
void State::restore(Scene& s)const{
    if(s.objects.size()!=objects.size()||s.groups.size()!=groups.size()||s.materials.size()!=materials.size())throw std::runtime_error("Checkpoint does not match the scene");
    s.groups=groups;s.objects=objects;s.lights=lights;s.materials=materials;s.paths=paths;s.sky=sky;s.stars=stars;s.speed=speed;s.climate=climate;s.hydrology=hydrology;
}
Project readProject(const std::filesystem::path& file,Generator& g){
    Project p;p.origin=std::filesystem::absolute(file);p.source=load(file);
    auto j=parse(p.source,paths::utf8(file));
    keys(j,"",{"format","version","base","name","generator","assets","materials","groups","instances","lights","paths","bookmarks","environment","edits","render","preset"});
    require(string(j,"format","","",true)=="astra.scene","/format","expected astra.scene");
    require(integer(j,"version",0,"",1,1)==1,"/version","expected version 1");
    p.base=string(j,"base","empty","");
    require(p.base=="empty"||p.base=="studio"||p.base=="mirror"||p.base=="rt64"||p.base=="crystal-cavern"||p.base=="orbital-megastructure","/base","unknown generator "+p.base);
    if(j.contains("generator")){
        auto& a=j.at("generator");std::string at="/generator";
        keys(a,at,{"sectors","rings","lattice","detail","seed","scale","speed","lights","forest"});
        g.forest=num(a,"forest",g.forest,at,.05f,2);
        g.sectors=integer(a,"sectors",g.sectors,at,24,96);g.rings=integer(a,"rings",g.rings,at,2,5);
        g.lattice=integer(a,"lattice",g.lattice,at,2,8);g.detail=integer(a,"detail",g.detail,at,0,2);
        g.seed=U(integer(a,"seed",int(g.seed),at,0,2147483647));
        g.scale=num(a,"scale",g.scale,at,.125f,8);g.lights=num(a,"lights",g.lights,at,0,8);
        g.speed=num(a,"speed",g.speed,at,0,20);
    }
    return p;
}
Scene compileProject(const Project& p,const Generator& g,std::stop_token stop){
    auto check=[&](){if(stop.stop_requested())throw std::runtime_error("Scene build cancelled");};
    check();Scene s;
    if(p.base=="orbital-megastructure")s=cachedOrbital(g,stop);
    else if(p.base=="rt64")s=observatory(g,stop);
    else if(p.base=="crystal-cavern")s=cavern(g,stop);
    else if(p.base=="studio"||p.base=="mirror")s=studio(p.base=="mirror");
    else if(p.base=="empty"){s.seed=g.seed;s.speed=g.speed;}
    else throw std::runtime_error("Unknown base scene "+p.base);
    check();
    if(p.source.empty()){s.validate();return s;}
    auto j=parse(p.source,paths::utf8(p.origin));
    s.name=string(j,"name",s.name,"");
    if(j.contains("environment"))environment(j.at("environment"),s);
    Ids materials,groups,objects,lights;
    for(U n=0;n<s.materials.size();++n)insert(materials,s.materials[n].name,n,"/materials");
    for(U n=0;n<s.groups.size();++n)insert(groups,s.groups[n].id,n,"/groups");
    for(U n=0;n<s.objects.size();++n)insert(objects,s.objects[n].id,n,"/instances");
    for(U n=0;n<s.lights.size();++n)insert(lights,s.lights[n].name,n,"/lights");
    each(j,"materials",8192,[&](auto& v,auto at){
        auto id=idOf(v,at);Material m;m.name=id;
        insert(materials,id,s.surface(material(v,m,at)),at);
    });
    if(s.materials.empty()){Material m;m.name="default";insert(materials,m.name,s.surface(m),"/materials");}
    std::unordered_map<std::string,Model> models;
    each(j,"assets",1024,[&](auto& v,auto at){
        check();auto id=idOf(v,at);Model asset;
        require(!models.contains(id),at+"/id","duplicate asset "+id);
        if(v.contains("file")){
            keys(v,at,{"id","file"});
            auto file=asPath(string(v,"file","",at,true));
            require(!file.is_absolute()&&!file.has_root_path(),at+"/file","use a relative asset path");
            asset=importModel(s,(p.origin.parent_path()/file).lexically_normal(),id,stop);
        }else{
            keys(v,at,{"id","material","type","size","radius","width","depth","a","b","start","end","segments","tip","path"});
            U mat=lookup(materials,string(v,"material","",at),at+"/material",0);
            asset.parts.push_back({primitive(s,v,id,at,mat),{},id});
        }
        require(s.bytes()<(384ull<<20),at,"authored geometry budget exceeded");
        models.emplace(id,std::move(asset));
    });
    for(U n=0;n<s.materials.size();++n)materials.emplace(s.materials[n].name,n);
    each(j,"groups",16384,[&](auto& v,auto at){
        keys(v,at,{"id","name","parent","transform","animation"});
        auto id=idOf(v,at);U parent=lookup(groups,string(v,"parent","world",at),at+"/parent");
        U n=s.group(string(v,"name",id,at),parent,matrix(v,at),movement(v,at));
        s.groups[n].id=id;insert(groups,id,n,at);
    });
    each(j,"instances",65000,[&](auto& v,auto at){
        check();keys(v,at,{"id","name","asset","parent","material","transform","tint","mask","minFootprint","pulse","pulseOffset","pulseCycles"});
        auto id=idOf(v,at);auto asset=string(v,"asset","",at,true);
        auto found=models.find(asset);require(found!=models.end(),at+"/asset","no asset "+asset);
        U parent=lookup(groups,string(v,"parent","world",at),at+"/parent");
        U mat=lookup(materials,string(v,"material","",at),at+"/material");
        M local=matrix(v,at);
        auto& parts=found->second.parts;
        if(parts.size()>1){
            parent=s.group(string(v,"name",id,at),parent,local);
            s.groups[parent].id=id;insert(groups,id,parent,at);local={};
        }
        for(U i=0;i<parts.size();++i){
            auto& part=parts[i];
            std::string key=parts.size()==1?id:id+"@"+std::to_string(i);
            U n=s.place(part.mesh,local*part.local,parent,mat,parts.size()==1?string(v,"name",id,at):part.name);
            auto& o=s.objects[n];o.id=key;insert(objects,key,n,at);o.tint=num(v,"tint",1,at,0,16);
            o.mask=U(integer(v,"mask",255,at,0,255));o.minFootprint=num(v,"minFootprint",0,at,0,1024);
            o.pulse=num(v,"pulse",0,at,0,1);o.pulseOffset=num(v,"pulseOffset",0,at,-100,100);
            o.pulseCycles=U(integer(v,"pulseCycles",1,at,0,60));
        }
    });
    each(j,"lights",4096,[&](auto& v,auto at){
        Light l;l.name=idOf(v,at);insert(lights,l.name,U(s.lights.size()),at);
        s.lights.push_back(light(v,l,groups,objects,at));
    });
    auto camera=[&](Path item,const std::string& at){
        for(auto& preset:s.paths)require(item.id!=preset.id,at,"duplicate preset "+item.id);
        item.prepare();s.paths.push_back(std::move(item));
    };
    each(j,"paths",128,[&](auto& v,auto at){
        keys(v,at,{"id","title","seconds","closed","keys"});
        Path item;item.id=idOf(v,at);item.title=string(v,"title",item.id,at);
        item.closed=boolean(v,"closed",true,at);item.seconds=num(v,"seconds",60,at,.01f,86400);
        for(auto& sample:array(v,"keys",2048,at+"/"))
            item.keys.push_back(fromCamera(sample,at+"/keys/"+std::to_string(item.keys.size()),groups));
        camera(std::move(item),at);
    });
    each(j,"bookmarks",256,[&](auto& v,auto at){
        auto id=idOf(v,at);
        camera(Path{id,string(v,"title",id,at),{fromCamera(v,at,groups)},60,true,{}},at);
    });
    if(j.contains("edits")){
        auto& changes=j.at("edits");
        keys(changes,"/edits",{"objects","groups","materials","lights"});
        auto apply=[&](const char* key,const Ids& map,auto&& fn){
            if(!changes.contains(key))return;
            auto& block=changes.at(key);
            std::string at="/edits/"+std::string(key);
            require(block.is_object(),at,"expected an ID map");
            for(auto it=block.begin();it!=block.end();++it)fn(lookup(map,it.key(),at),it.value(),at+"/"+it.key());
        };
        apply("groups",groups,[&](U n,const J& v,const std::string& at){
            keys(v,at,{"transform"});s.groups.at(n).local=matrix(v,at);
        });
        apply("objects",objects,[&](U n,const J& v,const std::string& at){
            keys(v,at,{"transform","material","tint","mask"});auto& o=s.objects.at(n);
            if(v.contains("transform"))o.local=matrix(v,at);
            if(v.contains("material"))o.material=lookup(materials,string(v,"material","",at),at+"/material");
            o.tint=num(v,"tint",o.tint,at,0,16);
            U mask=U(integer(v,"mask",int(o.mask),at,0,255));
            if(mask)o.mask=mask;
            else o.setVisible(false);
        });
        apply("lights",lights,[&](U n,const J& v,const std::string& at){s.lights.at(n)=light(v,s.lights[n],groups,objects,at);});
        apply("materials",materials,[&](U n,const J& v,const std::string& at){s.materials.at(n)=material(v,s.materials[n],at);});
    }
    s.assignIds();if(s.paths.empty())addOverview(s);
    check();s.validate();return s;
}

std::string serializeProject(const Project& p,const Generator& g,const Scene& s,const State& before,
                             const std::filesystem::path& destination,std::string settings){
    J j=p.source.empty()?J::object():parse(p.source,"scene");
    j["format"]="astra.scene";j["version"]=1;j["base"]=p.base;j["name"]=s.name;
    if(p.base=="orbital-megastructure")j["generator"]={{"sectors",g.sectors},{"rings",g.rings},{"lattice",g.lattice},{"detail",g.detail},
        {"scale",g.scale},{"lights",g.lights},{"speed",g.speed},{"seed",g.seed}};
    if(p.base=="crystal-cavern")j["generator"]={{"detail",g.detail},{"scale",g.scale},{"lights",g.lights},{"speed",g.speed},{"seed",g.seed}};
    if(p.base=="rt64")j["generator"]={{"detail",g.detail},{"scale",g.scale},{"lights",g.lights},{"speed",g.speed},{"seed",g.seed},{"forest",g.forest}};
    if(j.contains("assets")){
        auto folder=std::filesystem::absolute(destination).parent_path();
        for(auto& asset:j["assets"])if(asset.contains("file")){
            auto source=(p.origin.parent_path()/asPath(asset.at("file").get<std::string>())).lexically_normal();
            auto relative=std::filesystem::relative(source,folder);
            require(!relative.empty()&&!relative.is_absolute(),"/assets","save on the same volume as referenced assets");
            asset["file"]=utf8(relative);
        }
    }
    j["environment"]={{"sky",vector(s.sky)},{"stars",s.stars},{"speed",s.speed}};
    if(s.hydrology.enabled)j["environment"]["hydrology"]=hydrologyFields(s.hydrology);
    if(auto& c=s.climate;c.enabled)j["environment"]["weather"]={
        {"fog",c.fog},{"snow",c.snow},{"wind",c.wind},{"visibility",c.visibility},{"daylight",c.daylight},
        {"tracking",c.tracking},{"traffic",c.traffic},{"beacons",c.beacons},{"vegetation",c.vegetation},
        {"interval",c.interval},{"cloudBase",c.cloudBase},{"steps",c.steps}};
    auto changed=[](M a,M b){return len2(a.o-b.o)+len2(a.x-b.x)+len2(a.y-b.y)+len2(a.z-b.z)>0;};
    for(Size i=0;i<s.groups.size();++i){
        auto& v=s.groups[i];
        if(changed(v.local,before.groups.at(i).local))j["edits"]["groups"][v.id]={{"transform",transform(v.local)}};
    }
    for(Size i=0;i<s.objects.size();++i){
        auto& v=s.objects[i];auto& a=before.objects.at(i);
        if(changed(v.local,a.local)||v.tint!=a.tint||v.material!=a.material||v.mask!=a.mask){
            j["edits"]["objects"][v.id]={{"transform",transform(v.local)},{"tint",v.tint},{"mask",v.mask},
                {"material",v.material==none?"":s.materials.at(v.material).name}};
        }
    }
    for(Size i=0;i<s.materials.size();++i){
        auto& v=s.materials[i];auto fresh=materialJson(v);
        if(fresh!=materialJson(before.materials.at(i)))j["edits"]["materials"][v.name]=fresh;
    }
    for(Size i=0;i<s.lights.size();++i){
        auto& v=s.lights[i];auto fresh=lightJson(s,v);
        if(fresh!=lightJson(s,before.lights.at(i)))j["edits"]["lights"][v.name]=fresh;
    }
    for(Size i=before.paths.size();i<s.paths.size();++i){
        auto& v=s.paths[i];
        if(v.keys.size()==1){
            J entry=cameraJson(v.keys.front(),s);entry["id"]=v.id;entry["title"]=v.title;j["bookmarks"].push_back(entry);
        }else{
            J entry={{"id",v.id},{"title",v.title},{"seconds",v.seconds},{"closed",v.closed}};
            for(auto& k:v.keys)entry["keys"].push_back(cameraJson(k,s));
            j["paths"].push_back(entry);
        }
    }
    if(!settings.empty()){
        auto v=parse(settings,"settings");j["render"]=v.at("render");j["preset"]=v.at("preset");
    }
    return j.dump(2)+"\n";
}
}
