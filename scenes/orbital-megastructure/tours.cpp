#include "factory.hpp"
namespace astra::meridian {
void Factory::tours(){
    auto add=[&](std::string id,std::string title,float seconds,std::vector<Camera> frames,bool closed=true){
        Path p{std::move(id),std::move(title),std::move(frames),seconds,closed,{}};
        for(auto& cam:p.keys){cam.eye*=gen.scale;cam.target*=gen.scale;}
        p.prepare();scene.paths.push_back(std::move(p));
    };
    add("inside-ring","Inside the Ring",86,{
        {{-565,-119,2420},{-463,-163,-160},{-.392f,1,0},58},
        {{-520,-209,2288},{-416,-112,-30},{-.31f,1,0},59},
        {{-400,-269,2212},{-371,-43,30},{-.16f,1,0},60},
        {{-283,-263,2336},{-442,-64,0},{-.048f,1,0},59},
        {{-228,-190,2525},{-504,-67,0},{.13f,1,0},57},
        {{-262,-51,2620},{-567,-11,0},{.048f,1,0},56},
        {{-370,28,2680},{-552,9,0},{-.15f,1,0},54},
        {{-503,8,2602},{-526,-70,-79},{-.31f,1,0},56}});
    std::vector<Camera> crossing;
    for(int i=0;i<14;++i){
        float a=tau*i/14,phi=.586f+std::sin(a)*.26f;
        V pos=polar(phi,2320+618*std::cos(a),201+280*std::sin(a-.3f));
        // Follow a bay from open truss to a near pass over the inner race.
        V target=polar(phi+1.49f+.09f*std::cos(a),860+200*std::cos(a),-95+95*std::cos(a)+110*std::sin(a));
        crossing.push_back({pos,target,unit(V{.24f,-.28f,1}+polar(phi,.15f*std::sin(a))),63});
    }
    add("crossing","The Crossing",104,std::move(crossing));
    add("axial-abyss","Axial Abyss",78,{
        {{-48,-52,1168},{66,31,-1300},{-.12f,1,0},56},
        {{-42,16,646},{49,-31,-1580},{-.06f,1,0},64},
        {{44,43,190},{34,-23,-1686},{.14f,1,0},74},
        {{73,12,-415},{-86,-8,-2040},{.29f,1,0},72},
        {{32,-61,-1123},{-33,41,-2589},{.47f,1,0},69},
        {{-39,-35,-1737},{51,-12,-2877},{.47f,1,0},67},
        {{-76,33,-2441},{5,-23,-3721},{.32f,1,0},72}},false);
    add("exterior","Exterior Monument",70,{
        {{-7168,5470,9620},{125,0,-140},{.05f,1,.17f},49},
        {{-5822,7082,10021},{288,10,-305},{.08f,1,.09f},51},
        {{-3590,8350,11695},{176,60,-390},{.14f,1,.03f},48},
        {{-1310,9010,13547},{147,62,-325},{.21f,1,0},46},
        {{2250,8854,14613},{-86,22,-150},{.23f,1,0},44}},false);
    std::vector<Camera> corridor;
    for(int i=0;i<=28;++i){
        float u=i/28.f;
        float a=-.961f+.765f*u,rail=railRadius;
        V source=polar(a,rail+5.5f+1.9f*std::cos(u*tau),railZ-3.2f*std::sin(tau*u));
        V aim=polar(a+.079f,rail-1,railZ-26-31*std::sin(2*tau*u+.5f));
        corridor.push_back({source,aim,-polar(a),66});
    }
    add("industrial","Industrial Flythrough",72,std::move(corridor),false);
    std::vector<Camera> orbit;
    for(int i=0;i<16;++i){
        float a=tau*i/16;
        V eye={-455-96*std::cos(a),-90-102*std::sin(a),2463+137*std::sin(a+.32f)};
        V aim={-522+54*std::sin(a+.95f),-79-46*std::cos(a),-55};
        orbit.push_back({eye,aim,{-.274f-.088f*std::sin(a+.63f),1,0},56});
    }
    add("wallpaper","Desktop Loop",45,std::move(orbit));
}
}
