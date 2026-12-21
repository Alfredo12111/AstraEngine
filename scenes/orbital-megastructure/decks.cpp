#include "factory.hpp"

namespace astra::meridian {
void Factory::ring(const Deck& spec,int index){
    const bool heliostat=index==5;
    // Angular rates are derived from centripetal acceleration in m/s^2.
    float omega=spec.direction*std::sqrt(9.80665f*spec.gravity/(spec.r*gen.scale));
    M foundation=move({0,0,spec.z});
    if(heliostat)foundation=rz(-.41f)*rx(.82f)*ry(.23f);
    U orbit=scene.group(spec.name,root,foundation);
    U deck=scene.group("Rotating deck",orbit,rz(.091f*index),turning(omega,omega*1.38f));
    int n=gen.sectors*(heliostat?2:1);
    float step=tau/n,a=.5f*step,R=spec.r,h=spec.halfR,b=spec.halfZ,w=step*R;
    // Compartments have a dark common spine, staggered armour, a glazed band
    // and an open trussed rim. Only the two guide races are continuous.
    auto girth=levels("Pressure hull",[&](Builder& x,int q){
        auto band=[&](float r0,float r1,float z0,float z1,float width,U mat,int tess=4){
            x.arc(R+h*r0,R+h*r1,b*z0,b*z1,-a*width,a*width,mat,q?tess:std::max(2,tess/2),{},width<1);
        };
        band(-.77f,.19f,-.72f,.68f,1,m.dark);
        band(-.92f,-.69f,-.47f,.31f,.975f,m.alloy);
        band(-1,-.89f,-.19f,.13f,.95f,m.carbon);
        band(-1.02f,-.998f,-.105f,-.057f,.82f,m.window);
        // Inboard reflective windows face the neighbouring rings.
        band(-1.01f,-.995f,-.035f,.106f,.947f,m.mirror);
        band(-1.09f,-.71f,.39f,.65f,.939f,m.ceramic);
        band(-1.056f,-.72f,-.68f,-.49f,.986f,m.steel);
        for(float z:{-.74f,.74f}){
            band(.54f,.79f,z-.084f,z+.084f,1,m.steel);
            band(.76f,.84f,z-.039f,z+.047f,.937f,m.titanium);
            band(-.94f,-.66f,z-.118f,z+.12f,1,m.steel);
            band(-.965f,-.938f,z-.035f,z+.036f,1,m.guide);
            V p=polar(-a,R+h*.13f,z*b),q0=polar(0,R+h*.68f,z*b),r=polar(a,R+h*.13f,z*b);
            x.beam(p,q0,.073f*h,.106f*h,m.ivory);x.beam(q0,r,.073f*h,.106f*h,m.ivory);
        }
        // Interleaved vertical X frames connect both faces of the rim.
        for(float j:{-1.f,1.f}){
            V left=polar(-a,R+.66f*h,j*.74f*b),right=polar(a,R+.66f*h,-j*.74f*b);
            x.beam(left,right,h*.069f,h*.081f,m.alloy,{1,0,0});
        }
        radial(x,0,R+.71f*h,0,h*.17f,w*.082f,b*1.55f,m.steel);
        if(q){
            for(int j=0;j<6;++j){
                float f=(j-2.5f)*a*.335f;
                radial(x,f,R-.999f*h,b*.04f,h*.067f,w*.017f,b*.408f,m.titanium);
                radial(x,f,R-1.094f*h,b*.535f,h*.031f,w*.077f,b*.035f,j==3?m.line:m.dark);
                if(q==2){
                    radial(x,f,R-.852f*h,b*.315f,h*.11f,w*.03f,b*.24f,m.ivory);
                    radial(x,f,R-.976f*h,-.307f*b,h*.124f,w*.026f,b*.201f,m.steel);
                }
            }
            for(float z:{-.58f,.583f}){
                x.torus(R+.265f*h,h*.051f,m.titanium,6,8,move({0,0,z*b}),-a,a);
                radial(x,0,R+.21f*h,z*b,h*.29f,w*.109f,h*.168f,m.steel);
            }
            band(-1.09f,-.985f,-.24f,-.206f,.88f,m.titanium);
            band(-1.083f,-.985f,.151f,.203f,.88f,m.titanium);
            if(q==2){
                for(int j=0;j<4;++j){
                    float z=b*(.213f+.04f*j);
                    x.torus(R-.943f*h,h*.013f,m.steel,7,8,move({0,0,z}),-a,a);
                }
            }
        }
    });
    std::array<Module,4> faces;
    for(int style=0;style<4;++style)faces[style]=levels("Deck plate "+std::to_string(style+1),[&](Builder& x,int q){
        auto plate=[&](float l,float r,float z,float thick,float angle,float span,U mat){
            x.arc(R+l*h,R+r*h,b*z,b*(z+thick),a*(angle-span),a*(angle+span),mat,q?4:2);
        };
        float shift=(style-1.5f)*.09f;
        bool bay=style==3;
        U mat=style==0?m.titanium:style==1?m.ceramic:style==2?m.alloy:m.steel;
        plate(-.72f,.20f,.639f,.166f,0,.986f,m.steel);
        plate(-.549f,.12f,.80f,.097f,0,.978f,m.carbon);
        plate(-.923f,-.672f,.84f,.116f,0,.928f,style==2?m.steel:m.ivory);
        plate(-.654f,-.56f,.818f,.056f,.075f,.86f,style==0?m.line:m.guide);
        if(!bay){
            plate(-.53f,.246f,.89f,.101f,shift,.826f,mat);
            plate(.035f,.214f,.985f,.026f,shift,.702f,m.dark);
            plate(.063f,.192f,1.01f,.015f,shift,.565f,style==1?m.titanium:m.guide);
        }else{
            plate(-.54f,.265f,.881f,.063f,0,.93f,m.dark);
            for(int i=-2;i<=2;++i){
                float p=i*.336f*a;
                V u=polar(p,R-.46f*h,.937f*b),v=polar(p,R+.187f*h,.937f*b);
                x.tube(u,v,w*.046f,i==0?m.ceramic:m.alloy,q?12:6);
                if(q)x.tube(mix(u,v,.19f),mix(u,v,.31f),w*.061f,m.titanium,8);
            }
        }
        if(style==0||style==2){
            // Heavy cap bridging the open truss for every other bay.
            plate(.209f,.89f,.765f,.121f,-shift,.338f,m.steel);
            plate(.28f,.813f,.884f,.06f,-shift,.286f,mat);
        }
        if(q){
            plate(-.465f,-.252f,.988f,.015f,.23f,.267f,style==1?m.porcelain:m.dark);
            if(!bay)for(int j=0;j<5;++j){
                float angle=(.022f+.106f*j)*a;
                radial(x,angle,R-.357f*h,1.007f*b,h*.18f,w*.022f,b*.016f,style==1?m.steel:m.titanium);
            }
            plate(-.855f,-.733f,.955f,.015f,-.31f,.356f,m.dark);
            plate(-.819f,-.779f,.969f,.013f,-.323f,.303f,m.window);
            if(q==2){
                for(int j=-4;j<=4;++j){
                    float f=j*a*.215f;
                    V p=polar(f,R-.887f*h,.955f*b);
                    x.tube(p,p+V{0,0,h*.017f},std::min(h*.018f,w*.023f),m.dark,6);
                    radial(x,f,R-.524f*h,.995f*b,.031f*h,.016f*w,.031f*b,m.steel);
                }
            }
        }
    });
    auto guide=levels("Illuminated sill",[&](Builder& x,int q){
        const float r=R-h*1.091f;
        x.arc(r-7,r+1,.415f*b,.624f*b,-a*.94f,a*.94f,m.carbon,q?6:3);
        x.arc(r-9,r-5,.444f*b,.53f*b,-a*.85f,a*.85f,m.guide,q?6:3);
        // The landing indicators face both into the cylinder and axially.
        x.arc(R-.57f*h,R-.515f*h,b*1.032f,b*1.052f,-a*.71f,a*.71f,m.window,q?6:3);
        x.arc(R-.61f*h,R-.475f*h,b*1.005f,b*1.035f,-a*.75f,a*.75f,m.dark,q?6:3);
        if(q)for(int k=-2;k<=2;++k){
            float angle=k*.301f*a;
            radial(x,angle,r-10,b*.58f,8,.084f*w,b*.05f,k?m.window:m.line);
            radial(x,angle,R-.547f*h,b*1.053f,h*.065f,w*.02f,b*.011f,m.carbon);
        }
    });
    auto locks=levels("Docking bell",[&](Builder& x,int q){
        auto sleeve=[&](float x1,float x2,float r,U finish){
            x.tube({R+x1*h,0,0},{R+x2*h,0,0},r,finish,q?16:8);
        };
        float radius=std::min(w*.22f,h*.55f);
        sleeve(.17f,.96f,radius,m.steel);
        sleeve(.88f,1.24f,radius*.85f,m.ceramic);
        sleeve(1.21f,1.31f,radius,m.titanium);
        sleeve(1.31f,1.35f,radius*.8f,m.carbon);
        sleeve(1.35f,1.356f,radius*.51f,m.guide);
        if(q)for(int j=0;j<6;++j)sleeve(.27f+.096f*j,.298f+.096f*j,radius*1.13f,m.alloy);
    });
    auto fins=levels(heliostat?"Collector wing":"Thermal radiator",[&](Builder& x,int q){
        float len=heliostat?515.f:h*.85f;
        float rootR=R+h*.745f;
        float breadth=std::min(w*.78f,h*1.33f);
        x.box({rootR,0,0},{h*.225f,breadth*.39f,b*.57f},m.steel);
        x.beam({rootR,0,0},{rootR+len,0,0},23,19,m.titanium);
        int strips=q?8:4;
        for(float sy:{-1.f,1.f}){
            for(int j=0;j<strips;++j){
                float t=len*.84f/strips,d=len*.145f+(j+.5f)*t;
                x.box({rootR+d,sy*breadth*.245f,0},{t*.945f,breadth*.49f,10},heliostat?m.silicon:m.alloy);
                if(q)x.box({rootR+d+t*.464f,sy*breadth*.245f,0},{1.8f,breadth*.49f,13},m.steel);
            }
            x.box({rootR+len*.564f,sy*breadth*.486f,0},{len*.857f,6,13},m.ceramic);
        }
        x.box({rootR+len*.981f,0,0},{9,breadth,15},m.titanium);
    });
    for(int j=0;j<n;++j){
        M spin=rz(j*step);
        U bay=scene.group("Bay "+std::to_string(j+1),deck,spin);
        int style=(j%7==0)?3:int(noise(j,index+55)*3);
        set(girth,bay,{},.88f+.22f*noise(j,index));
        set(faces[style],bay);
        set(faces[(style+1)%4],bay,rx(pi));
        if(!heliostat){
            U id=set(guide,bay,{},.79f,1.25f);
            auto& panel=scene.objects[id];panel.pulse=.27f;panel.pulseOffset=6.f*j/n;panel.pulseCycles=3;
        }
        if(!heliostat&&j%8==1)set(locks,bay);
        else if(heliostat?j%8<5:((index==3||index==2)&&j%10>=6))
            set(fins,bay,move({R,0,0})*rx(heliostat?.36f:.72f)*move({-R,0,0}));
    }
    if(heliostat){
        auto guider=levels("Gimbal channel",[&](Builder& x,int q){
            x.arc(R-228,R-191,-136,105,-a,a,m.dark,4,{},false);
            x.arc(R-231,R-218,78,127,-a*.94f,a*.94f,m.ceramic,4);
            if(q)for(int j=-2;j<=2;++j)radial(x,j*a*.32f,R-233,6,14,11,68,m.titanium);
        });
        for(int i=0;i<n;++i)set(guider,orbit,rz(i*step));
    }
}
}
