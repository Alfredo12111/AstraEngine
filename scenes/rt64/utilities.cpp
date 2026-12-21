#include "site.hpp"
#include "engine/geometry/exterior.hpp"
#include "engine/environment/atmosphere.hpp"
namespace astra::north {
namespace {
void lines(Site& a,U parent){
    auto& f=a.f;
    Builder post("Precast distribution pole");
    post.cone(-y*.46f,y*11.54f,.221f,.119f,f.stone,9);
    post.box({.17f,.924f,.064f},{.293f,2.53f,.34f},f.shutter);
    for(float level:{.586f,1.85f})post.box({.068f,level,.03f},{.57f,.112f,.49f},f.truss);
    for(float h:{9.43f,10.839f}){
        post.box(y*h,{3.11f,.147f,.153f},f.cast);
        post.box(y*(h+.097f),{3.14f,.047f,.149f},f.drift);
        for(float sign:{-1.f,1.f}){
            post.beam(y*(h-.839f),{sign*1.14f,h,0},.069f,.071f,f.flange);
            V ceramic{sign*1.312f,h,0};
            post.tube(ceramic,ceramic+y*.469f,.042f,f.truss,7);
            for(int j=0;j<3;++j)post.cone(ceramic+y*(.118f+j*.091f),ceramic+y*(.2f+j*.091f),.125f,.063f,f.cream,8);
        }
    }
    U pole=a.mesh(post);
    Builder lamp("Gooseneck road lantern");
    line(lamp,{{0,7.25f,0},{-.13f,7.5f,0},{-.32f,7.68f,0},{-1.89f,8.273f,0},{-2.21f,8.269f,0}},.056f,f.cast);
    lamp.tube({0,6.69f,0},{-1.21f,8,0},.044f,f.cast,6);
    lamp.box({-2.31f,8.141f,0},{1.03f,.212f,.476f},f.cast,rz(-.05f));
    lamp.box({-2.31f,8.021f,0},{.81f,.075f,.412f},f.glow,rz(-.05f));
    U arm=a.mesh(lamp);
    const V bases[]={{15.67f,0,146},{19.43f,0,115},{21.26f,0,85},{15.62f,0,58},
                     {4.92f,0,29},{17.64f,0,13.61f},{36.54f,0,7.58f},{44.3f,0,-16.5f},{49,0,-46.18f}};
    V prior{};
    for(U i=0;i<std::size(bases);++i){
        V p=bases[i];p.y=a.height(p.x,p.z)-.1f;
        a.s.place(pole,move(p),parent);
        if(i==3||i==4||i==1)a.s.place(arm,move(p),parent);
        if(i){
            // Each span turns a few hundredths of a radian around the line
            // between its pin centres. The endpoints never leave the ceramic.
            for(float sign:{-1.f,1.f})for(float h:{9.871f,11.276f}){
                V anchor=prior+V{sign*1.312f,h,0};
                V delta=p-prior;
                Motion breeze;breeze.driver=Driver::Gust;breeze.axis=unit(delta);
                breeze.sway=.062f;breeze.cycles=5+i*.39f;breeze.offset=h*.07f+i*.18f;
                U channel=a.s.group("Suspended span",parent,move(anchor),breeze);
                Builder cable("Overhead feed");
                std::array<V,18> wire;
                float curve=length(delta)*.032f;
                for(int j=0;j<18;++j){
                    float t=j/17.f;
                    wire[j]=delta*t-y*(curve*(1-std::cosh((2*t-1)*.69f)/std::cosh(.69f))*5.1f);
                }
                cable.sweep(wire,.025f,f.cast,5,false);
                a.add(cable,channel);
            }
        }
        prior=p;
    }
}
void substation(Site& a,U parent){
    auto& f=a.f;
    Builder b("Transformer / ribbed oil tank");
    b.box({0,.128f,0},{7.86f,.56f,5.17f},f.cut);
    b.box({0,.458f,0},{7.91f,.133f,5.21f},f.drift);
    b.box({0,1.88f,0},{4.16f,2.71f,2.24f},f.cold);
    b.box({0,3.21f,0},{4.38f,.136f,2.47f},f.truss);
    b.box({0,3.34f,0},{4.431f,.147f,2.51f},f.drift);
    for(float side:{1.f,-1.f}){
        for(int j=0;j<25;++j){
            float offset=(j-12)*.158f;
            b.box({offset,1.73f,1.302f*side},{.067f,2.166f,.567f},f.flange);
            for(float h:{.732f,2.664f})b.tube({offset,h,side},{offset,h,1.477f*side},.044f,f.cast,5,false);
        }
        for(int j=0;j<3;++j){
            V v{1.16f*(j-1),3.32f,side*.67f};
            b.tube(v,v+y*1.17f,.094f,f.cast,8);
            for(int i=0;i<6;++i)b.cone(v+y*(i*.151f),v+y*(i*.151f+.115f),.228f,.13f,f.cream,8);
            V q=v+y*1.123f;
            line(b,{q,q+y*.46f,q+x*.21f+y*.72f,q+V{.91f,.91f,1.14f*side},q+V{1.57f,1.56f,1.39f*side}},.038f,f.cast);
        }
        for(float j:{-1.f,1.f})b.beam({j*3.24f,.51f,side*2.06f},{j*3.24f,6.37f,side*2.06f},.142f,.187f,f.steel);
        b.box({0,6.01f,side*2.06f},{6.79f,.21f,.28f},f.steel);
        b.box({0,6.146f,side*2.06f},{6.8f,.061f,.279f},f.drift);
    }
    b.box({2.79f,1.36f,.447f},{1.17f,1.74f,1.21f},f.truss);
    b.box({2.79f,1.39f,1.086f},{1.052f,1.518f,.085f},f.cold);
    a.add(b,parent,move({32,0,2}));
}
void pipes(Site& a,U p){
    Builder b("District heating / return circuit");
    auto& f=a.f;
    for(int j=0;j<2;++j){
        float s=j*.619f;
        V a1{16.17f,1.42f,2.57f+s},a2{-16.47f,1.42f,2.57f+s};
        line(b,{{21.87f+s,2.521f,1.69f},{21.87f+s,2.521f,2.17f+s},{21.13f+s,1.42f,2.57f+s},
                a1,a2,a2-y*.08f,{-16.96f,.55f,2.57f+s},{-16.96f,-.43f,2.57f+s}},.252f,f.pipe,12);
        for(int k=0;k<17;++k){
            V d=a2+x*(.49f+k*2.18f);
            b.tube(d,d+x*.124f,.286f,f.truss,10);
            b.tube(d+x*.021f,d+x*.078f,.296f,f.oxide,10,false);
            b.tube(d+y*.203f,d+x*(k==16?1.85f:2.18f)+y*.203f,.099f,f.snow,6,false);
        }
    }
    for(int i=0;i<8;++i){
        V d{-15.4f+i*4.97f,.596f,2.87f};
        b.box(d,{.474f,1.211f,1.51f},f.cut);
        b.box(d+y*.534f,{.66f,.168f,1.73f},f.truss);
    }
    a.add(b,p);
}

void checkpoint(Site& a,U group,const exterior::Fabric& kit){
    auto& f=a.f;
    // The wings follow the plough line on the inside of the curve.
    float left=a.road(26)-5.04f,right=a.road(26)+5.27f;
    for(int i=0;i<4;++i){
        bool wall=i==0||i==3;
        float start=i==0?left-47:i==1?left-12:i==2?right:right+19;
        float length=i==0?35.f:i==1?12.f:i==2?19.f:28.f;
        Builder b(wall?"Precast perimeter / relief panels":"Wire boundary");
        kit.fence(b,length,int(std::round(length/3.3f)),513+i,false,wall);
        a.add(b,group,move({start,0,26}));
    }
    Builder gate("Counterweighted lifting barrier");
    V pin{left+1.23f,1.41f,26};
    gate.box(pin-y*.752f,{.74f,1.677f,.68f},f.truss);
    gate.box(pin-y*.072f,{.816f,.24f,.809f},f.steel);
    gate.tube(pin+z*.15f,pin+z*.648f,.217f,f.cast,14);
    M arm=rz(1.187f);
    pin+=z*.494f;
    gate.box(pin-arm.x*.714f,{1.46f,.298f,.172f},f.cold,arm);
    for(int k=0;k<18;++k)gate.box(pin+arm.x*((k+.5f)*.446f),{.446f,.166f,.159f},k%2?f.dark:f.white,arm);
    gate.box(pin-arm.x*.95f,{.67f,.512f,.373f},f.cast,arm);
    gate.box({right-.92f,.631f,26.46f},{.151f,1.43f,.229f},f.steel);
    for(float d:{-.141f,.141f})gate.box({right-.92f,1.35f,26.46f+d},{.167f,.243f,.073f},f.cast);
    kit.sign(gate,{right+.7f,0,26.53f},-.056f,false);
    a.add(gate,group);
    Builder hut("Timekeeper's booth");
    hut.box({0,.105f,0},{3.12f,.493f,2.86f},f.cut);
    hut.box({0,1.616f,0},{2.678f,2.53f,2.491f},f.cold);
    for(int i=0;i<4;++i){
        M m=ry(i*pi*.5f)*move({0,1.994f,i%2?1.355f:1.264f});
        window(hut,m,2.09f,1.033f,3,1,f,i==1?f.pane:i==3?f.glass:f.glow);
        for(int k=0;k<16;++k)hut.box(m.point({k*.146f-1.09f,-1.026f,0}),{.032f,.929f,.061f},f.truss,m);
        hut.box(m.point({0,-.573f,.042f}),{2.32f,.055f,.194f},f.steel,m);
    }
    hut.box({0,2.94f,0},{3.24f,.228f,3.19f},f.truss);
    hut.box({0,3.129f,0},{3.26f,.167f,3.222f},f.drift);
    hut.box({0,2.682f,1.406f},{.681f,.132f,.23f},f.lamp);
    hut.tube({-.751f,2.68f,-.82f},{-.751f,3.999f,-.82f},.139f,f.cast,10);
    hut.cone({-.751f,4.03f,-.82f},{-.751f,4.132f,-.82f},.229f,.047f,f.truss,10);
    a.add(hut,group,move({right+1.58f,.02f,22.8f}));
}
void footway(Site& a,U group,const exterior::Fabric& kit){
    // The packed path stays on the building side of the steam return.
    // Dirty melt-water and compacted heel and toe pockets break the snow.
    if(!a.g.detail)return;
    auto& f=a.f;
    using exterior::field2;
    Rng r{a.g.seed^0x4f21fu};
    Builder b("Shift change / frost and footprints");
    for(int i=0;i<18;++i){
        float u=-13.28f+1.62f*i;
        b.box({u,-.077f,-.71f},{1.592f,.209f,2.34f},i%6?f.shutter:f.plinth,rx(.007f*(r.value()-.55f)));
        if(i<13||i>=15){
            float h=.174f+r.value()*.038f;
            b.box({u,-.017f,-1.975f},{1.607f,h,.182f},f.cut);
            if(i%7)kit.drift(b,{u,.011f,-2.074f},{1.476f,.119f+.22f*r.value(),.645f},-.16f*r.value(),7373+i);
        }
        if(i%3)kit.drift(b,{u,-.025f,.713f},{1.495f,.14f+.35f*r.value(),.696f},.168f*r.value(),4121+i);
    }
    for(int i=0;i<2;++i)b.box({8.58f,-.079f,-2.83f-i*1.74f},{3.17f,.217f,1.716f},f.sill);
    a.add(b,group,{},5);
    // Local coordinates are tangent along the route and across its crown.
    // Reconstruct the nearest pair of prints analytically for each sample.
    for(int i=0;i<2;++i){
        V start=i?V{8.43f,.033f,-1.65f}:V{-14.02f,.033f,-.71f};
        M frame=move(start)*ry(i?pi*.5f:0.f);
        float span=i?2.925f:27.9f;
        auto sample=[&](float u,float v){
            float x0=u*span,w=(.5f-v)*2.64f;
            float drift=field2(x0*1.39f,w*1.64f);
            float hollow=field2(x0*.419f+28.11f,w*.71f+3.24f);
            float h=.048f+.083f*(drift-.46f)+.034f*(hollow-.39f);
            float offset=w-.15f*std::sin(x0*1.164f)-.095f*std::cos(2.27f*x0);
            float heel=0.f;
            for(float foot:{-.11f,.11f}){
                float step=x0/1.246f+(foot>0.f?.5f:0.f);
                float stride=(step-std::floor(step+.5f))*1.246f;
                float across=offset-foot-stride*foot*.63f;
                float toe=sq((stride-.069f)*10.f)+sq(across*14.7f);
                float sole=sq((stride+.089f)*14.52f)+sq(across*16.f);
                heel=std::max(heel,1.f-smooth(.44f,1.27f,std::min(toe,sole)));
            }
            float close=i?1.f:1.f-smooth(22.48f,23.075f,x0);
            float melted=smooth(.54f,.861f,.36f*drift+.64f*hollow);
            float amount=h-.037f*heel*close-.048f*melted+.128f*smooth(.541f,1.19f,std::abs(w))*hollow;
            amount-=.32f*smooth(1.071f,1.32f,std::abs(w));
            amount-=.28f*(1.f-smooth(0.f,.269f,std::min(x0,span-x0)));
            return V{amount,heel*close,melted};
        };
        auto crust=geometry::patch("Crusted footpath",a.g.detail==2?(i?78:644):(i?41:272),a.g.detail==2?48:24,false,
            [&](float u,float v){return frame.point({u*span,sample(u,v).x,(.5f-v)*2.64f});},
            [&](float u,float v){
                auto m=sample(u,v);
                if(m.y>.494f)return f.slush;
                if(m.z>.58f)return f.plough;
                return m.x>.088f?f.snow:f.drift;
            });
        a.s.objects[a.s.place(a.s.asset(std::move(crust)),{},group)].minFootprint=11;
    }
}
void forecourt(Site& a,U group,const exterior::Fabric& kit){
    auto& f=a.f;
    Builder b("Turning bay / thawed gravel");
    kit.apron(b,{-23.13f,.016f,14.45f},7,3,3.257f,5156643,false);
    for(int i=0;i<2;++i){
        V p{-32.98f+i*1.28f,.049f,9.32f};
        b.box(p+y*.846f,{1.14f,1.92f,.643f},f.truss);
        b.box(p+V{0,.949f,.321f},{1.017f,1.54f,.062f},f.cold);
        for(int j=0;j<6;++j)b.box(p+V{0,1.19f+j*.055f,.36f},{.79f,.026f,.044f},f.cast);
        b.box(p+y*1.864f,{1.19f,.147f,.72f},f.snow);
    }
    Rng r{a.g.seed^1318u};
    for(int i=0;i<42;++i){
        float u=i<18?(-59+r.value()*41.f):(-3.8f+r.value()*44.7f);
        float v=25.32f+(i%3)*.772f;
        kit.drift(b,{u,a.height(u,v),v},{.941f+r.value()*2.34f,.54f+r.value()*.36f,1.4f},r.value()*.28f,5261+i);
    }
    for(int i=0;i<17;++i){
        V p{-12.2f+1.965f*i,-.087f,10.324f};
        b.box(p,{1.94f,.373f,.861f},f.cut);
        for(float s:{-1.f,1.f})b.box(p+z*(s*.39f)+y*.158f,{1.95f,.297f,.147f},f.stone);
        for(int j=0;j<14;++j)b.box(p+V{-.91f+.138f*j,.213f,0},{.044f,.053f,.695f},f.cast);
        if(i%3)kit.drift(b,p+V{.19f,.12f,.332f},{1.23f,.351f,.84f},r.value()*.4f,770+i);
    }
    for(int i=0;i<230;++i){
        float d=15.09f+17.9f*r.value();
        float u=a.road(d)+(r.value()-.5f)*5.96f;
        V p{u,a.height(a.road(d),d)+.21f,d};
        float k=.033f+r.value()*.099f;
        b.cone(p-y*.021f,p+y*(k*.249f),k,.583f*k,i%3?f.cut:f.earth,5,false);
    }
    a.add(b,group);
}
}
void Site::utilities(){
    U district=s.group("Basin services",root);
    exterior::Fabric kit{f.shutter,f.dark,f.cut,f.oxide,f.steel,f.cream,f.snow,f.drift,f.glass};
    lines(*this,district);
    substation(*this,district);
    pipes(*this,district);
    checkpoint(*this,district,kit);
    forecourt(*this,district,kit);
    footway(*this,district,kit);
}
}
