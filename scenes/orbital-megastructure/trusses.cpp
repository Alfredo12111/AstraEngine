#include "factory.hpp"
namespace astra::meridian {
void Factory::bridges(){
    U hub=scene.group("Causeways / fixed stator",root);
    constexpr float z=862;
    constexpr float rail=177;
    const float extent=decks[std::min(3,gen.rings-1)].r;
    float top[5]{};
    for(int i=0;i<gen.rings;++i){
        const auto& d=decks[i];float r=d.r;
        top[i]=d.z+1.18f*d.halfZ+32;
        int count=gen.sectors;
        float a=pi/count;
        auto bank=levels("Maglev bearing",[&](Builder& b,int q){
            b.arc(r-52,r+62,-18,28,-a,a,m.dark,4,{},false);
            b.arc(r-65,r-36,-34,41,-a,a,m.titanium,4,{},false);
            b.arc(r+46,r+76,-36,42,-a*.94f,a*.94f,m.steel,4);
            b.arc(r-29,r+34,28,43,-a*.72f,a*.72f,m.ceramic,4);
            if(q){
                b.arc(r-70,r-64,8,19,-a*.984f,a*.984f,m.guide,6);
                b.arc(r-11,r+24,43,46,-a*.51f,a*.51f,m.alloy,4);
                radial(b,-.412f*a,r+12,49,12,a*r*.14f,11,m.line);
            }
        });
        U race=scene.group(std::string(d.name)+" bearing",hub,move({0,0,top[i]}));
        for(int j=0;j<count;++j)set(bank,race,rz(tau*j/count));
    }
    auto tower=levels("Spoke and lift rail",[&](Builder& b,int q){
        int span=int((extent-565)/185);
        girder(b,{585,0,z},{extent,0,z},119,101,14,span,m.steel,m.titanium,q);
        // Pressurized transit and return service. The rail runs above
        // the truss, with a continuous collector and end stops.
        b.tube({601,0,z},{extent,0,z},32,m.steel,q?16:8);
        b.box({(extent+585)*.5f,rail,z+60},{extent-585,85,12},m.carbon);
        for(float y:{-41.f,41.f})b.box({(extent+585)*.5f,rail+y,z+70},{extent-585,12,12},m.titanium);
        b.box({(extent+585)*.5f,rail,z+67},{extent-585,12,8},m.alloy);
        // Keep the whole moving carriage clear of the axial mast at
        // shellRadius. Outriggers attach from underneath both guide rails.
        for(int j=0;j<=span;++j){
            float r=mix(601.f,extent-16.f,float(j)/span);
            b.box({r,(rail+31)*.5f,z+44},{29,rail+18,19},m.steel);
            b.beam({r,52,z-42},{r,rail,z+39},14,21,m.alloy,{1,0,0});
            if(q)b.box({r,rail+22,z+43},{24,11,10},j%4==0?m.line:m.ceramic);
        }
        for(int i=0;i<gen.rings;++i){
            float r=decks[i].r,t=top[i];
            girder(b,{r,0,t+34},{r,0,z-49},96,84,18,int((z-t)/220)+1,m.steel,m.alloy,q,{1,0,0});
            b.tube({r,0,t+15},{r,0,z-42},26,m.ceramic,q?12:6);
            b.box({r,0,t+76},{132,164,68},m.alloy);
            b.box({r,0,z-58},{199,160,89},m.steel);
            for(float side:{-1.f,1.f}){
                if(r+side*176>extent)continue;
                b.beam({r,0,z-259},{r+side*176,0,z-54},54,32,m.titanium,{0,1,0});
                if(q)b.box({r,side*67,z-62},{172,34,49},m.ceramic);
            }
        }
        b.box({shellRadius,0,1039},{132,148,119},m.dark);
        girder(b,{shellRadius,0,920},{shellRadius,0,1208},120,106,19,4,m.ceramic,m.steel,q,{1,0,0});
        for(float a:{-.115f,.115f})b.beam({shellRadius,0,1033},polar(a,shellRadius,1207),19,25,m.titanium);
        if(q){
            for(int j=0;j<span;++j){
                float x=mix(585.f,extent,(j+.5f)/span);
                b.tube({x-7,0,z},{x+7,0,z},41,m.dark,12);
                for(float side:{-1.f,1.f}){
                    b.box({x,side*63,z+41},{51,19,40},m.steel);
                    b.box({x,side*75,z+41},{32,5,12},j%3==0?m.window:m.carbon);
                }
            }
        }
    });
    Module car=levels("Service carriage",[&](Builder& b,int q){
        b.box({0,0,0},{94,102,24},m.steel);
        b.box({0,0,31},{131,82,53},m.ceramic);
        b.box({0,0,57},{112,56,12},m.silicon);
        for(float j:{-1.f,1.f}){
            b.box({63*j,0,41},{9,79,14},m.window);
            b.box({0,j*41,32},{103,8,24},m.dark);
            if(q)for(int k=0;k<6;++k)b.box({k*17.f-43,j*45,32},{9,5,11},m.window);
        }
    });
    // Two light wells on each stator give the moving decks grazing light
    // even after the solar terminator passes. Hardware is above the swept
    // volume. The luminous face and sampled disk use a common transform.
    U white=scene.surface({"Service arc lamp",V(.76f),.5f,V{56,59,64}*gen.lights});
    Builder bezel("Service light / bracket");
    bezel.box({0,0,-57},{95,81,26},m.dark);
    bezel.tube({0,0,-66},{0,0,-87},42,m.titanium,16);
    bezel.tube({0,0,-86},{0,0,-91},40,m.carbon,20);
    U housing=store(std::move(bezel));
    Builder emitter("Service light / aperture");
    emitter.tube({0,0,-90},{0,0,-93},36,white,28);
    U aperture=store(std::move(emitter));
    for(int i=0;i<piers;++i){
        U spoke=scene.group("Pier "+std::to_string(i+1),hub,rz(pierAngle+i*tau/piers));
        set(tower,spoke);
        for(float r:{1660.f,2680.f}){
            if(r>extent-190)continue;
            M pose=move({r,0,z});
            scene.place(housing,pose,spoke);
            U id=scene.place(aperture,pose,spoke);
            scene.lights.push_back({"Stator flood "+std::to_string(i+1)+(r<2000?" A":" B"),
                LightKind::Disk,scene.materials[white].emission,pose.point({0,0,-93.1f}),
                {0,0,-1},36*gen.scale,.9f,.7f,spoke,id});
        }
        Motion slide;slide.travel={(extent-1120)*.5f,0,0};slide.cycles=.35f+.037f*i;slide.offset=i*.217f;
        U lift=scene.group("Lift",spoke,move({(extent+650)*.5f,rail,z+88}),slide);
        set(car,lift);
    }
    // The outer collector has its own tilted stator. Attach it along the
    // common line of nodes, outside the swept volume of the last habitat.
    M tilt=rz(-.41f)*rx(.82f)*ry(.23f);
    V nodes=unit(cross(tilt.z,{0,0,1}));
    float angle=std::atan2(nodes.y,nodes.x);
    for(float sign:{1.f,-1.f}){
        float phi=angle+(sign<0?pi:0);V dir=nodes*sign;
        float anchor=pierAngle+std::round((phi-pierAngle)*piers/tau)*tau/piers;
        Builder b("Gimbal outrigger");
        V knee=dir*5240+V{0,0,z},begin=polar(anchor,extent,z);
        girder(b,begin,knee,106,84,17,13,m.steel,m.ceramic,gen.detail);
        girder(b,knee,dir*5890,127,87,23,7,m.steel,m.ceramic,gen.detail);
        b.box(knee,{154,160,162},m.dark,rz(phi));
        b.ball(dir*5847,71,m.steel,20,12);
        scene.place(store(std::move(b)),{},hub);
    }
}
}
