#include "engine/geometry/builder.hpp"
namespace astra {
Scene studio(bool mirror){
    Scene w;w.name=mirror?"Mirror test":"Light well";w.sky=V(.014f);
    U wall=w.surface({"Limestone",V(.62f),.74f});
    U steel=w.surface({"Brushed",V(.83f),.2f,{},.95f});
    U mirrorMetal=w.surface({"Mirror",V(.97f),.03f,{},1});
    U black=w.surface({"Black ceramic",V(.09f),.49f});
    U left=w.surface({"Copper",{.63f,.19f,.09f},.66f});
    U right=w.surface({"Blue",{.09f,.3f,.44f},.62f});
    U glow=w.surface({"Emitter",V(.2f),.6f,V(13)});
    Builder b("Chamber");
    b.box({0,-3,0},{12,.25f,13},wall);
    b.box({0,3,0},{12,.25f,13},wall);
    b.box({0,0,-4},{12,6,.2f},wall);
    b.box({-5,0,0},{.25f,6,12},left);
    b.box({5,0,0},{.25f,6,12},right);
    for(int i=-5;i<=5;++i)b.box({i*.82f,0,-3.85f},{.1f,6,.24f},black);
    if(mirror){
        b.box({0,0,-2},{6,5,.25f},mirrorMetal);
        b.box({0,0,6.3f},{1.6f,1.6f,.2f},glow);
    }else{
        b.ball({-1.8f,-1.36f,0},1.5f,mirrorMetal,48,24);
        b.box({1.66f,-1.52f,-.33f},{2.1f,2.75f,2.1f},black,ry(.43f));
        b.torus(1.02f,.21f,steel,56,12,move({1.67f,1,-.4f})*ry(-.54f));
        for(int i=0;i<7;++i)b.tube({-4.5f,-2.5f,-3+i*.55f},{-4.5f,2.4f,-3+i*.55f},.13f,steel);
    }
    w.place(w.asset(b.take()));
    Builder disk("Emitter");disk.tube({0,2.79f,0},{0,2.81f,0},1.43f,glow,40);
    U id=w.place(w.asset(disk.take()));
    w.lights.push_back({"Canopy",LightKind::Disk,V(13),{0,2.78f,0},{0,-1,0},1.43f,.9f,.7f,0,id});
    w.paths.push_back({"studio","Chamber",{{{0,0,mirror?4.f:7.5f},{0,0,0},{0,1,0},52}},60,true,{}});
    w.paths[0].prepare();w.assignIds();w.validate();return w;
}
}
