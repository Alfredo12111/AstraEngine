#include "factory.hpp"
namespace astra::meridian {
void Factory::drive(){
    U axis=scene.group("Umbra / spindle",root);
    constexpr float start=536,interval=504;
    constexpr int rotors=8;
    int vanes=gen.sectors/2;
    const float step=tau/vanes,a=.5f*step;
    std::array<Module,3> crowns;
    for(int style=0;style<3;++style){
        float R=style==0?402.f:style==1?383.f:359.f;
        crowns[style]=levels("Compressor "+std::to_string(1+style),[&](Builder& b,int q){
            int n=q?6:3;
            b.arc(R+5,457,-78,36,-a,a,m.dark,n,{},false);
            b.arc(R,446,37,81,-a*.947f,a*.947f,style==2?m.titanium:m.ceramic,n);
            b.arc(449,495,-60,67,-a*.845f,a*.845f,m.steel,n);
            b.arc(R-20,R+20,-103,-72,-a,a,m.dark,n,{},false);
            b.arc(R-7,R+14,-51,-34,-a*.8f,a*.8f,m.guide,n);
            b.arc(R-18,R+17,62,95,-a*.977f,a*.977f,m.titanium,n);
            b.arc(R-34,R-18,75,103,-a*.979f,a*.979f,style==0?m.line:m.guide,n);
            b.arc(R-39,R-32,49,79,-a*.948f,a*.948f,m.titanium,n);
            b.arc(R-41,R-38,-64,55,-a*.969f,a*.969f,m.dark,n);
            b.arc(R-44,R-40,-32,6,-a*.824f,a*.824f,style==1?m.line:m.guide,n);
            b.arc(R-33,R-16,38,71,-a,a,m.dark,n,{},false);
            b.arc(R+18,R+49,81,86,-a,a,m.carbon,n,{},false);
            b.arc(R+22,R+39,86,90,-a*.69f,a*.69f,m.window,n);
            // Stepped vanes cantilever out over the compressor opening.
            float e=375;
            b.beam(polar(-a*.47f,R-16,102),polar(a*.29f,439,119),e*a*.51f,35,m.steel);
            radial(b,a*.32f,426,100,59,e*a*.64f,73,m.alloy);
            if(q){
                b.arc(R-7,R+14,4,26,-a,a,m.mirror,n,{},false);
                b.arc(455,502,-35,9,-a*.86f,a*.86f,m.titanium,n);
                b.arc(440,479,68,76,-a*.63f,a*.63f,m.guide,n);
                b.beam(polar(-a*.43f,R-9,121),polar(a*.33f,438,139),e*a*.26f,7,m.ceramic);
                for(int j=0;j<4;++j){
                    float f=(-.71f+.32f*j)*a;
                    radial(b,f,R-13,-6,16,e*a*.055f,117,m.steel);
                    if(q==2){
                        radial(b,f,463,79,36,e*a*.072f,14,m.dark);
                        V p=polar(f,R+61,82);
                        b.tube(p,p+V{0,0,6},e*a*.047f,m.titanium,6);
                    }
                }
            }
        });
    }
    // Clear radial run to the intake blades. The maglev race is stationary.
    for(int i=0;i<rotors;++i){
        float z=start-i*interval;
        float sign=(i&1)?-1.f:1.f;
        U g=scene.group("Rotor "+std::to_string(i+1),axis,move({0,0,z})*rz(i*.37f),turning(sign*(.03f+.003f*i),sign*.19f));
        for(int j=0;j<vanes;++j)set(crowns[i%3],g,rz(step*j),(.93f+noise(j+64*i)*.12f)/(1+i*.36f));
    }
    Module track=levels("Magnetic suspension",[&](Builder& b,int q){
        b.arc(518,555,-51,55,-a,a,m.steel,q?6:3,{},false);
        b.arc(512,574,-23,17,-a*.884f,a*.884f,m.dark,4);
        b.arc(516,537,55,71,-a*.941f,a*.941f,m.titanium,4);
        b.arc(539,552,52,70,-a*.90f,a*.90f,m.guide,4);
        b.arc(555,564,-10,19,-a*.66f,a*.66f,m.window,4);
        if(q){
            b.arc(508,519,26,40,-a*.87f,a*.87f,m.guide,4);
            for(int i=-2;i<=2;++i)radial(b,i*a*.31f,558,23,46,a*39,32,m.ceramic);
        }
    });
    Module spine=levels("Reactor rib",[&](Builder& b,int q){
        girder(b,{605,0,0},{605,0,interval},112,98,18,q?5:3,m.steel,m.ceramic,q,{1,0,0});
        b.tube({594,0,0},{594,0,interval},34,m.alloy,q?16:8);
        for(float side:{-1.f,1.f}){
            b.tube({663,side*43,0},{663,side*43,interval},11,m.titanium,8);
            if(q)b.tube({663,side*23,0},{663,side*23,interval},6,m.steel,8);
        }
        for(int j=0;j<4;++j){
            float z=interval*(j+.5f)/4;
            b.box({542,0,z},{27,72,106},j==0?m.steel:m.dark);
            b.box({527,0,z},{9,33,71},j==0?m.window:m.alloy);
        }
    });
    Module core=levels("Suspended induction vessel",[&](Builder& b,int q){
        int n=q?20:10;
        b.tube({0,0,-166},{0,0,126},73,m.steel,n);
        b.cone({0,0,126},{0,0,207},73,44,m.ceramic,n);
        b.cone({0,0,-227},{0,0,-166},32,72,m.alloy,n);
        for(int j=-2;j<=2;++j){
            float z=j*57.f;
            b.tube({0,0,z-9},{0,0,z+12},89,j==0?m.line:m.titanium,n);
            if(q)b.tube({0,0,z+15},{0,0,z+20},80,m.dark,n);
        }
        b.tube({0,0,198},{0,0,222},49,m.dark,n);
        b.tube({0,0,222},{0,0,227},35,m.flare,n);
        b.tube({0,0,226},{0,0,235},24,m.silicon,n);
        if(q)for(int j=0;j<8;++j){
            float f=tau*j/8;V x=polar(f,94,-105),y=polar(f,94,120);
            b.tube(x,y,7,m.alloy,6);
            b.tube(polar(f,72,-132),x,7,m.steel,6);
            b.tube(y,polar(f,64,146),7,m.steel,6);
        }
    });
    U stage=scene.group("Stationary cradle",axis);
    for(int i=0;i<rotors;++i){
        float z=start-interval*i;
        for(int j=0;j<vanes;++j)set(track,stage,move({0,0,z})*rz(step*j));
        if(i==0)continue;
        for(int j=0;j<piers;++j){
            M radialMount=move({0,0,z})*rz(pierAngle+tau*j/piers);
            set(spine,stage,radialMount);
            if(i==1||i==4||i==7)set(core,stage,radialMount*move({730,0,247}));
        }
    }
    Module bow=levels("Intake yoke",[&](Builder& b,int detail){
        girder(b,{587,0,start},{587,0,863},120,90,17,3,m.steel,m.ceramic,detail,{1,0,0});
        b.box({613,0,717},{88,151,111},m.alloy);
        b.beam({600,0,564},{763,0,823},57,68,m.steel,{0,1,0});
        b.beam({540,0,807},{462,0,816},78,92,m.dark);
        b.box({474,0,816},{63,95,118},m.ceramic);
        b.tube({474,0,870},{474,0,880},29,m.line,12);
    });
    // Seven suspended aperture heads. Their front faces are also sampled
    // as physical disk lights for next-event estimation in the shaft.
    Builder lamp("Emitter / collimator");
    lamp.tube({0,0,-3},{0,0,3},25,m.flare,28);
    U disk=store(std::move(lamp));
    for(int j=0;j<piers;++j){
        float phi=pierAngle+tau*j/piers;
        M pose=rz(phi);set(bow,stage,pose);
        auto at=pose*move({474,0,756});
        U id=scene.place(disk,at,stage);
        scene.objects[id].pulse=.16f;scene.objects[id].pulseOffset=float(j)/piers;scene.objects[id].pulseCycles=2;
        scene.lights.push_back({"Inductor "+std::to_string(j+1),LightKind::Disk,scene.materials[m.flare].emission,
            at.point({0,0,-3.1f}),{0,0,-1},25*gen.scale,.9f,.7f,stage,id});
    }
    // The moving shutter leaves pivot in the axial gap between the intake
    // and the first rotor. Their angular sweep is limited by the yokes.
    Module louver=levels("Iris blade",[&](Builder& b,int detail){
        b.box({-43,0,0},{117,49,12},m.titanium);
        b.box({-42,0,8},{105,26,4},m.silicon);
        b.tube({0,0,-12},{0,0,18},16,m.steel,10);
        if(detail)for(int t=0;t<5;++t)b.box({-86.f+t*17,0,11},{5,30,3},m.alloy);
    });
    for(int j=0;j<piers;++j){
        Motion motion;motion.cycles=.6f;motion.sway=.21f;
        auto hinge=scene.group("Iris "+std::to_string(j+1),stage,rz(pierAngle+tau*j/piers)*move({457,0,833})*rz(-.33f),motion);
        set(louver,hinge);
    }
}
}
