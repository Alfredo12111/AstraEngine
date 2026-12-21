#include "factory.hpp"
namespace astra::meridian {
void Factory::railway(){
    // Down is radially outward in the pressurised service galleries. The
    // passage opens to the axial void on the port side (negative local Z).
    const float R=railRadius;
    U rim=scene.group("Dorsal / service gallery",root,move({0,0,railZ}));
    constexpr int n=144;
    constexpr float step=tau/n,a=step*.5f;
    auto panel=levels("Service gallery",[&](Builder& b,int q){
        float lo=R-21,hi=R+12;
        // Three-piece floor and recessed channels.
        b.arc(hi,hi+5,-24,24,-a,a,m.dark,5,{},false);
        b.arc(hi-.9f,hi,-9.2f,9.2f,-a*.97f,a*.97f,m.dark,5);
        b.arc(hi-.95f,hi,-6,6,-a,a,m.carbon,5,{},false);
        b.arc(lo-5,lo,-24,24,-a,a,m.steel,6,{},false);
        b.arc(lo,lo+2.7f,17,22,-a,a,m.alloy,6,{},false);
        // The far wall, machinery and cable runs.
        b.arc(lo,hi,21,25,-a,a,m.dark,5,{},false);
        for(float side:{-1.f,1.f}){
            float z=side*14;
            b.arc(hi-.6f,hi,z-3.45f,z+3.45f,-a*.969f,a*.969f,m.steel,5);
            z=side*9.7f;
            b.arc(hi-1.21f,hi,z-.43f,z+.43f,-a*.935f,a*.935f,m.line,6);
            z=side*7.6f;
            b.arc(lo,lo+1.3f,z-2,z+2,-a,a,m.carbon,5,{},false);
            b.arc(lo+1.3f,lo+1.45f,z-.89f,z+.89f,-a*.6f,a*.6f,m.line,6);
        }
        // Return manifold, strutwork and heat exchangers.
        for(int j=0;j<4;++j){
            float x=lo+5.6f+j*5.8f;
            b.torus(x,j?1.56f:2.23f,j%2?m.alloy:m.titanium,q?9:5,q?12:6,move({0,0,18}),-a,a);
            if(q)for(float f:{-.66f,.66f})
                b.torus(x,j?1.97f:2.65f,m.dark,3,10,move({0,0,18}),a*(f-.038f),a*(f+.038f));
        }
        b.arc(hi-6,hi,14.5f,21,-a*.9f,a*.9f,m.alloy,6);
        // Repeated bulkhead frame, tapered at the roof and sill.
        for(float side:{-1.f,1.f}){
            float z=side*16.f;
            b.box({R-2,0,z},{27,3.8f,3.5f},m.ceramic);
            b.beam({lo+1,0,side*8},{lo+9,0,z},4,3.6f,m.titanium,{0,1,0});
            b.beam({hi-6,0,z},{hi,0,side*10},4,3.5f,m.alloy,{0,1,0});
            b.box({R-4,0,z-side*1.79f},{12,1.6f,.41f},m.carbon);
            b.box({R-4,0,z-side*2.04f},{8,1.2f,.22f},side>0?m.window:m.line);
        }
        b.box({lo+1,0,0},{3.5f,4.4f,29},m.ceramic);
        b.box({lo+3,0,0},{1.4f,2.4f,8},m.dark);
        b.arc(hi-3.1f,hi,-23,-18,-a,a,m.ceramic,5,{},false);
        if(q){
            // Hand rail, maintenance ladder, cable tray and segmented deck surface.
            for(float h:{3.6f,4.7f})b.torus(hi-h,.19f,m.titanium,7,6,move({0,0,-18}),-a,a);
            for(int j=-4;j<=4;++j){
                float y=j*a*.213f;
                b.tube(polar(y,hi-4.7f,-18),polar(y,hi,-18),.24f,m.alloy,6);
                radial(b,y,hi-3,14.25f,3,1.75f,1,m.carbon);
                radial(b,y,hi-.941f,0,.074f,.115f,17,m.dark);
                if(q==2){
                    radial(b,y,hi-.72f,14,.34f,1.23f,6,m.dark);
                    for(float z:{-7.f,7.f}){
                        V p=polar(y,hi-.94f,z);
                        b.tube(p,p-polar(y,.144f),.165f,m.titanium,6);
                    }
                    for(int k=0;k<4;++k)radial(b,y,hi-4.21f+k*.76f,13.71f,.34f,1.39f,.14f,m.steel);
                }
            }
            for(int k=0;k<5;++k){
                b.torus(lo+1.18f,.43f,k%3?m.titanium:m.mirror,7,8,move({0,0,k*1.38f-2.76f}),-a,a);
            }
            for(float y:{-1.f,1.f}){
                b.box({lo+2.1f,y*10,0},{2,1.47f,8.4f},m.dark);
                b.box({lo+3.1f,y*10,0},{.45f,1.66f,6.7f},m.titanium);
            }
            if(q==2)for(float z:{-16.f,16.f}){
                for(int k=0;k<5;++k){
                    b.tube({R-12+k*5,2,z},{R-12+k*5,2.35f,z},.46f,m.dark,6);
                }
            }
        }
    });
    auto shelter=levels("Equipment pocket",[&](Builder& b,int q){
        b.arc(R-21,R+11,-24,-20,-a*.906f,a*.906f,m.dark,6);
        b.arc(R-15,R+7,-20,-19,-a*.917f,a*.917f,m.steel,6);
        for(float sy:{-1.f,1.f}){
            radial(b,sy*a*.543f,R-3,-18.2f,15,14,3,m.alloy);
            radial(b,sy*a*.543f,R-4,-16.4f,10,12,1,m.dark);
            for(int k=0;k<(q?9:4);++k)
                radial(b,sy*a*.543f,R-8+k*(q?1.f:2.f),-15.62f,.5f,10,.87f,k==1?m.window:m.steel);
        }
        girder(b,{R+13,0,-5},{1216,0,-55},20,21,4,5,m.titanium,m.ceramic,q);
    });

    // The track plate and service rack are separate spatial pages. Their
    // slots keep stable IDs while the runtime admits nearby detail by glyph
    // footprint. The closed pressure floor behind them remains visible.
    Module inspection=levels("Access rack",[&](Builder& b,int q){
        float lo=R-21,hi=R+12;
        int n=q?7:3;
        for(float side:{-1.f,1.f}){
            float z=side*5.3f;
            b.arc(hi-1.04f,hi-.84f,z-.62f,z+.62f,-a,a,m.carbon,n,{},false);
            b.arc(hi-1.16f,hi-1,z-.29f,z+.29f,-a,a,m.titanium,n,{},false);
            b.arc(hi-1.08f,hi-1,z-1.89f,z-1.55f,-a*.93f,a*.93f,m.alloy,n);
            b.arc(hi-1.1f,hi-.98f,side*8-.55f,side*8+.55f,-a*.86f,a*.86f,m.carbon,n);
            for(int j=-2;j<=2;++j){
                float u=j*a*.373f;
                radial(b,u,hi-1.13f,side*8,.13f,.92f,.9f,j==0?m.guide:m.steel);
                if(q){
                    for(int k:{-1,1})radial(b,u+k*a*.083f,hi-1.125f,side*8,.11f,.39f,.91f,m.alloy);
                }
            }
            b.arc(lo+1.2f,lo+2.49f,side*11.8f-1.75f,side*11.8f+1.75f,-a,a,m.dark,n,{},false);
            if(q)for(int j=-4;j<=4;++j){
                float u=j*a*.217f;
                radial(b,u,lo+2.53f,side*11.8f,.21f,1.f,3.16f,m.titanium);
                radial(b,u,lo+2.7f,side*11.8f,.14f,.74f,2.1f,j%3?m.carbon:m.guide);
            }
        }
        for(int j=-3;j<=3;++j){
            float u=j*a*.286f;
            b.arc(hi-1.05f,hi-.92f,-3.13f,3.13f,u-.132f*a,u+.132f*a,m.dark,2);
            b.arc(hi-1.08f,hi-1.f,-2.67f,2.67f,u-.111f*a,u+.111f*a,j%3?m.steel:m.alloy,2);
            if(q==2){
                for(int k=-3;k<=3;++k)radial(b,u+k*a*.028f,hi-1.101f,0,.07f,.205f,4.9f,m.carbon);
                for(float side:{-1.f,1.f}){
                    radial(b,u+.076f*a,hi-1.09f,side*2.97f,.095f,.33f,.22f,m.ivory);
                    radial(b,u-.076f*a,hi-1.09f,side*2.97f,.095f,.33f,.22f,m.ivory);
                }
            }
        }
    });
    Module conduit=levels("Cooling manifold",[&](Builder& b,int q){
        // A long conduit with inboard junctions. Coarse chunks retain the
        // silhouette while near ones expose couplers, stem bolts and fins.
        for(int s:{-1,1}){
            float ang=a*.57f*s;
            radial(b,ang,R-3,16.f,21,4.8f,2.7f,m.steel);
            radial(b,ang,R-3,14.44f,16,4.f,1.f,m.dark);
            radial(b,ang,R-4,13.88f,9.5f,2.8f,.27f,m.carbon);
            radial(b,ang,R-10.1f,13.83f,.65f,2.f,.25f,m.line);
            for(int k=0;k<(q?9:3);++k)radial(b,ang,R-8+k*(q?1.f:3.f),13.68f,.41f,2.6f,.4f,m.titanium);
            if(q==2){
                for(int k:{-1,1})for(int j:{-1,1}){
                    V v=polar(ang+.0017f*k,R-3+6.9f*j,13.9f);
                    b.tube(v,v-V{0,0,.38f},.293f,m.alloy,6);
                }
            }
        }
    });
    for(int j=0;j<n;++j){
        M x=rz(step*j);
        if(gen.detail>0){
            set(inspection,rim,x,.86f+.13f*noise(j,42),5.8f);
            set(conduit,rim,x,.72f+.22f*noise(j,43),4.6f);
        }
        set(panel,rim,x);
        if(j%4==2)set(shelter,rim,x);
    }
    // Aim a compact spotlight out of each ceiling diffuser. The alternating
    // offset rakes across the pipe run and handrails instead of flattening
    // the whole gallery. Flux scales with the square of the model scale.
    for(int j=0;j<n;++j){
        for(int side:{-1,1}){
            float theta=step*(j+side*.19f);
            scene.lights.push_back({"Walklight "+std::to_string(2*j+(side>0?2:1)),LightKind::Spot,
                V((side>0?985.f:515.f)*sq(gen.scale)*gen.lights),polar(theta,R-19.39f,side*7.6f),
                unit(polar(theta+.27f*side,1,.12f*side)),.05f,.78f,.28f,rim});
        }
    }
}
}
