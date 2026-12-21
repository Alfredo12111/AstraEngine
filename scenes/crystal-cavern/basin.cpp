#include "basin.hpp"

namespace astra::karst {
Minerals::Minerals(Scene& s){
    using enum Finish;
    auto paint=[&](std::string name,V albedo,float roughness,Finish type,float varied=.12f,float transmission=0,float index=1.5f,V emission=V{}){
        return s.surface({std::move(name),albedo,roughness,emission,0,varied,transmission,index,type});
    };
    shale=paint("Carboniferous shale",{.154f,.161f,.166f},.86f,Strata,.39f);
    basalt=paint("Black dolostone",{.088f,.103f,.122f},.83f,Strata,.33f);
    limestone=paint("Fracture limestone",{.286f,.282f,.264f},.69f,Strata,.36f);
    chalk=paint("Aragonite rind",{.51f,.47f,.409f},.57f,Flowstone);
    wet=paint("Drowned marl",{.129f,.159f,.168f},.28f,Strata,.56f);
    silt=paint("Glacial flour",{.313f,.344f,.308f},.9f,Strata,.28f);
    travertine=paint("Banded travertine",{.318f,.324f,.287f},.45f,Flowstone,.53f);
    vein=paint("Hydrothermal seam",{.546f,.58f,.54f},.24f,Flowstone);
    lake=paint("Upper and lower lakes",{.28f,.52f,.55f},.064f,Pool,0,.993f,1.333f);
    river=paint("Travertine race",{.49f,.66f,.65f},.138f,Runoff,.08f,.81f,1.334f);
    rain=paint("Water curtains",{.61f,.793f,.844f},.25f,Cascade,.16f,.55f,1.333f);
    jet=paint("Whitewater",{.759f,.894f,.927f},.38f,Cascade,.17f,.17f,1.334f);
    foam=paint("Aerated water",{.833f,.916f,.922f},.64f,Froth,.22f);
    mist=paint("Spindrift",{.681f,.808f,.84f},.36f,Froth,.24f,.73f,1.333f);
    hypha=paint("Saprophytic stems",{.286f,.307f,.272f},.72f,Flowstone,.16f);
    cap=paint("Foxfire",{.395f,.614f,.486f},.39f,Microbe,.38f,0,1.51f,{.196f,.433f,.273f});
    lichen=paint("Lucent film",{.342f,.468f,.389f},.69f,Microbe,.15f,0,1.48f,{.061f,.16f,.113f});
    cleavage=paint("Cleavage lamellae",{.732f,.875f,.889f},.46f,Cleavage,.07f,.88f,1.052f);
    glass[0]=paint("Rock crystal",{.693f,.904f,.945f},.067f,Crystal,.09f,.941f,1.548f);
    glass[1]=paint("Selenite",{.851f,.917f,.894f},.176f,Crystal,.11f,.779f,1.524f);
    glass[2]=paint("Chlorite phantom",{.468f,.807f,.679f},.096f,Crystal,.14f,.851f,1.552f);
    glass[3]=paint("Smoky quartz",{.433f,.497f,.567f},.143f,Crystal,.16f,.716f,1.544f);
    glass[4]=paint("Dogtooth calcite",{.893f,.847f,.704f},.221f,Crystal,.117f,.631f,1.603f);
    glass[5]=paint("Blue anhydrite",{.456f,.686f,.882f},.119f,Crystal,.124f,.813f,1.579f);
}
Basin::Basin(Scene& world,const Generator& options,std::stop_token token):s(world),g(options),stop(token),m(s){
    s.name="Selenite / Subterranean Crystal Cavern";s.seed=g.seed;s.metres=g.scale;s.speed=g.speed;
    s.sky={.053f,.067f,.075f};
    s.hydrology.enabled=true;
    root=s.group("Fold belt",0,scale(V(g.scale)));
    wall=s.group("Buried passage system",root);
    reefs=s.group("Reef limestone",root);roof=s.group("Vault and drapery",root);
    beds=s.group("Dissolution terraces",root);dolines=s.group("Collapse arches",root);
    delta=s.group("Rimstone delta",root);trenches=s.group("Flooded galleries",root);
    beach=s.group("Talus and shore",root);crowns=s.group("Crystalline islands",root);
    grove=s.group("The selenite forest",root);water=s.group("Catchment",root);life=s.group("Twilight colonies",root);
    s.waterways.bounds={-1530,2180,-2070,1880};
    s.waterways.lower=-668;
    s.waterways.openings={F4{-158,0,-273,165},F4{417,0,-1210,258},F4{-1065,0,245,149},
                          F4{1520,0,-195,203},F4{-1940,-280,-463,228},F4{42,0,110,63}};
    s.lights.push_back({"Fissure daylight",LightKind::Sun,V{3.52f,3.74f,3.86f}*g.lights,{},unit({.415f,-1,.178f}),.019f});
}
void Basin::check()const{
    if(stop.stop_requested())throw std::runtime_error("Cavern build cancelled");
}
U Basin::add(U group,Mesh mesh,U mask,M local){
    return instance(group,{s.asset(std::move(mesh))},local,mask);
}
U Basin::instance(U group,Levels levels,M local,U mask,U mat,float minimum,float tint,std::string name){
    U id=s.place(levels.high,local,group,mat,std::move(name));
    auto& v=s.objects[id];v.medium=levels.medium;v.coarse=levels.low;v.mask=mask;v.minFootprint=minimum;v.tint=tint;
    return id;
}
}
namespace astra {
Scene cavern(const Generator& g,std::stop_token stop){
    if(g.detail<0||g.detail>2||!std::isfinite(g.scale)||g.scale<.125f||g.scale>8)
        throw std::runtime_error("Invalid cavern generator");
    Scene world;
    karst::Basin region(world,g,stop);
    region.check();region.catalog();region.shell();region.cathedrals();region.terraces();
    region.check();region.gardens();region.submerged();region.cataracts();region.seep();region.cameras();
    region.check();world.assignIds();world.validate();
    return world;
}
}
