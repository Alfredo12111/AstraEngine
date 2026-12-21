#include "factory.hpp"
namespace astra::meridian {
Factory::Factory(const Generator& params,std::stop_token stop):gen(params),token(stop){
    check();
    auto between=[](float n,float a,float b){return n>=a&&n<=b;};
    if(gen.sectors<24||gen.sectors>96||gen.rings<2||gen.rings>5||gen.lattice<2||gen.lattice>8||
        gen.detail<0||gen.detail>2||!between(gen.scale,.125f,8)||!between(gen.speed,0,20)||!between(gen.lights,0,8))
        throw std::runtime_error("Meridian generator settings exceed supported range");
    scene.name="Meridian / Orbital Megastructure";scene.seed=gen.seed;scene.speed=gen.speed;
    root=scene.group("Meridian",0,scale(V(gen.scale)));
    // Reflectances in linear light. Window hot spots are emissive geometry, not decals.
    auto metal=[&](std::string name,V color,float r,float metallic,float variety=.08f){
        return scene.surface({name,color,r,{},metallic,variety});
    };
    m.ceramic=metal("Lunar ceramic",{.69f,.69f,.68f},.52f,.08f,.05f);
    m.ivory=metal("Heat shield",{.88f,.87f,.83f},.38f,.16f);
    m.steel=metal("Structural steel",{.35f,.40f,.48f},.38f,.52f);
    m.titanium=metal("Brushed titanium",{.61f,.65f,.72f},.27f,.63f);
    m.dark=metal("Blackened steel",{.072f,.086f,.104f},.59f,.43f);
    m.carbon=metal("Carbon",{.017f,.022f,.029f},.72f,.17f);
    m.mirror=metal("Optical silver",{.94f,.96f,.99f},.072f,.97f,.015f);
    m.alloy=metal("Firebreak alloy",{.46f,.42f,.38f},.53f,.25f);
    m.porcelain=metal("Polished porcelain",{.83f,.86f,.95f},.19f,.18f);
    m.silicon=metal("Photovoltaic",{.035f,.062f,.09f},.16f,.72f);
    auto lamp=[&](std::string name,V e){return scene.surface({name,V(.55f),.4f,e*gen.lights});};
    m.guide=lamp("Photoluminescent sill",{.14f,.16f,.19f});
    m.window=lamp("Habitat windows",{1.07f,.93f,.78f});
    m.line=lamp("White light pipes",{1.9f,2.17f,2.4f});
    m.flare=lamp("Fusion apertures",{6.2f,6.7f,7.4f});
}
void Factory::light(){
    scene.sky={.062f,.072f,.088f};
    scene.stars=.57f;
    scene.lights.push_back({"Primary",LightKind::Sun,{6.5f,6.3f,6.04f},{},unit({-.37f,-.357f,-1.f}),.00465f});
}
void girder(Builder& b,V a,V c,float width,float depth,float size,int n,U mat,U shade,int detail,V up){
    V axis=unit(c-a),y=unit(cross(up,axis),tangent(axis)),z=cross(axis,y);
    y*=.5f*width;z*=.5f*depth;
    for(float sy:{-1.f,1.f})for(float sz:{-1.f,1.f}){
        V d=y*sy+z*sz;b.beam(a+d,c+d,size,size,mat,z);
    }
    for(int k=0;k<n;++k){
        V p=mix(a,c,float(k)/n),q=mix(a,c,float(k+1)/n);
        float d=k&1?-1.f:1.f;
        for(float side:{-1.f,1.f}){
            b.beam(p+y*d+z*side,q-y*d+z*side,.68f*size,.62f*size,shade,z);
            b.beam(p+z*d+y*side,q-z*d+y*side,.64f*size,.54f*size,mat,y);
            if(detail>0){
                b.beam(p+z+y*side,p-z+y*side,.5f*size,.58f*size,shade,y);
                b.beam(p+y+z*side,p-y+z*side,.46f*size,.63f*size,mat,z);
            }
        }
    }
    for(V p:{a,c})for(float side:{-1.f,1.f}){
        b.beam(p+z+y*side,p-z+y*side,size,size,mat,y);
        b.beam(p+y+z*side,p-y+z*side,size,size,mat,z);
    }
}
}
namespace astra {
Scene orbital(const Generator& params,std::stop_token stop){
    using namespace meridian;
    Factory build(params,stop);
    build.light();build.drive();build.cage();build.railway();
    for(int i=0;i<params.rings;++i)build.ring(decks[i],i);
    build.ring(decks[5],5);
    build.bridges();build.tours();build.check();
    build.scene.assignIds();build.scene.validate();return std::move(build.scene);
}
}
