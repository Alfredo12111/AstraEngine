#include "site.hpp"
namespace astra::north {
namespace {
constexpr int ribs=48;
constexpr float step=tau/ribs;

void facets(Site& a){
    auto& f=a.f;Rng r{a.g.seed+1642};
    Builder skin("Duralumin / individual panels"),rim("Rim channels and access steps");
    // Flat stock fastened to a milled parabolic rib. The backing sheet sits
    // just below the skins and remains visible in each expansion gap.
    constexpr int courses=20;
    float r0=2.28f;
    for(int j=0;j<courses;++j){
        float r1=mix(2.28f,32.f,float(j+1)/courses);
        int n=j<2?24:(j<7?48:(j<14?96:144));
        for(int i=0;i<n;++i){
            float da=tau/n,lo=i*da,hi=(i+1)*da;
            int count=288/n;
            float offset=(r.value()-.5f)*.015f;
            U mat=f.panel[std::clamp(int((r.value()+r.value())*3.4f+(j>10?.65f:0)),0,7)];
            float gap=(j%4==0?.091f:.027f);
            float seam=(i%(n>=96?n/48:1)==0?.038f:.014f);
            auto facet=[&](float t,float radius,float delta){return polar(t,radius,surfaceZ(radius)+delta);};
            for(int k=0;k<count;++k){
                float u=float(k)/count,v=float(k+1)/count;
                float u0=mix(lo,hi,u),v0=mix(lo,hi,v);
                skin.quad(facet(u0,r0,-.114f),facet(u0,r1,-.114f),facet(v0,r1,-.114f),facet(v0,r0,-.114f),f.dark);
                auto corner=[&](float t,float rad){return facet(mix(lo+seam/rad,hi-seam/rad,t),rad,offset);};
                V p=corner(u,r0+gap),q=corner(u,r1-.017f),s=corner(v,r1-.017f),t=corner(v,r0+gap);
                skin.quad(p,q,s,t,mat);
                if(j%4==0)skin.quad(p,t,t-z*.088f,p-z*.088f,f.cast);
                if(k==0&&a.g.detail>0)skin.quad(p,p-z*.088f,q-z*.088f,q,f.cast);
            }
        }
        r0=r1;
    }
    a.add(skin,a.tilt);
    float top=surfaceZ(32);
    rim.arc(31.84f,32.06f,top-.48f,top+.038f,0,tau,f.cream,192);
    rim.arc(31.78f,32.13f,top-.54f,top-.44f,0,tau,f.cast,192);
    rim.torus(32.07f,.069f,f.bolt,192,6,move(z*top));
    rim.torus(32.08f,.061f,f.steel,192,6,move(z*(top-.379f)));
    for(int i=0;i<ribs*2;++i){
        float angle=i*step*.5f;
        rim.box(polar(angle,32.06f,top-.232f),{.14f,.122f,.51f},f.steel,rz(angle));
        if(i%4==0)rim.box(polar(angle,31.05f,top-1.51f),{1.58f,.73f,.12f},f.flange,rz(angle));
    }
    for(int dir:{-1,1}){
        V p{dir*32.f,0,top-.85f};
        rim.box(p+V{.3f*dir,0,0},{1.4f,2.53f,.135f},f.steel);
        for(float ix:{-.99f,.99f}){
            rim.beam(p+V{1.f*dir,ix,0},p+V{-1.2f*dir,ix,-1.76f},.082f,.1f,f.cast);
            rim.tube(p+V{1.f*dir,ix,0},p+V{1.f*dir,ix,1.21f},.045f,f.steel,6);
            rim.tube(p+V{1.f*dir,ix,1.21f},p+V{0,ix,1.21f},.046f,f.cream,6);
        }
        for(float h:{.6f,1.2f})rim.tube(p+V{1.f*dir,-1,h},p+V{1.f*dir,1,h},.046f,f.cream,6);
    }
    a.add(rim,a.tilt);
}
void lattice(Site& a){
    auto& f=a.f;
    constexpr float stations[]={3.1f,7.34f,11.84f,15.5f,19.35f,23.22f,26.98f,29.82f,31.92f};
    constexpr float back[]={6.48f,5.99f,5.81f,8.16f,10.96f,13.61f,16.41f,18.64f,21.12f};
    Builder rib("Space frame / double diagonal bay"),fine("Gussets and panel supports"),race("Receiver room rim");
    for(int j=0;j<9;++j){
        float r=stations[j],hi=surfaceZ(r)-.245f;
        V b=polar(0,r,back[j]),t=polar(0,r,hi),p=polar(step,r,back[j]),q=polar(step,r,hi);
        auto chord=[&](V v,V w,float d,U m){rib.tube(v,w,d,m,7,false);};
        chord(t,b,r<10?.146f:.092f,f.steel);
        chord(b,p,j==2?.23f:.115f,f.truss);
        chord(t,q,.102f,f.steel);
        if(j>=2){
            chord(j%2?b:t,j%2?q:p,.075f,f.truss);
            if(j==2||j==6||j==8)chord(j%2?t:b,j%2?p:q,.055f,f.cold);
        }
        if(j>=2){
            fine.box(b,{.425f,.48f,.24f},f.flange,ry(-.48f));
            for(float k:{-.142f,.142f})for(float h:{-.135f,.135f}){
                V m=b+ry(-.48f).vec({k,h,-.09f});
                fine.tube(m,m+V{.052f,0,-.102f},.048f,f.bolt,6);
            }
            fine.box(t,{.43f,.32f,.16f},f.truss);
        }
        if(j==8)break;
        float rn=stations[j+1];
        V l=polar(0,rn,back[j+1]),u=polar(0,rn,surfaceZ(rn)-.225f),w=rz(step).point(l);
        chord(t,u,.135f,f.truss);
        chord(b,l,j==2?.205f:.148f,f.cold);
        chord(b,u,.118f,f.steel);
        if(j>1)chord(t,l,.078f,f.truss);
        if(j>1){
            chord(b,w,.073f,f.flange);
            fine.tube(p,l,.051f,f.cream,5,false);
            V crown=mix(t,u,.5f),keel=mix(b,l,.5f);
            fine.tube(crown,keel,.058f,f.truss,5,false);
            for(float part:{.3333f,.6667f}){
                V mid=mix(t,u,part);
                fine.tube(mid,rz(step).point(mid),.067f,f.cast,5,false);
            }
            V tie=rz(step*.5f).point(t),anchor=rz(step*.5f).point(u);
            fine.tube(tie,anchor,.077f,f.steel,6,false);
            fine.tube(keel,anchor,.044f,f.cream,5,false);
        }
    }
    U frame=a.mesh(rib),joints=a.mesh(fine);
    for(int i=0;i<ribs;++i){
        M turn=rz(i*step);
        a.s.place(frame,turn,a.tilt);
        if(a.g.detail)a.s.objects[a.s.place(joints,turn,a.tilt)].minFootprint=14;
    }
    race.arc(10.99f,12.1f,4.03f,5.94f,0,tau,f.cold,96);
    race.arc(10.73f,12.25f,3.89f,4.16f,0,tau,f.steel,96);
    race.arc(11.16f,12.29f,5.79f,6.08f,0,tau,f.cream,96);
    race.tube(z*4.61f,z*11.73f,3.09f,f.flange,32);
    race.tube(z*4.19f,z*4.68f,3.24f,f.steel,32);
    for(int i=0;i<ribs;++i){
        float t=step*i;
        race.box(polar(t,12.11f,4.95f),{.19f,.114f,1.88f},f.truss,rz(t));
        if(i%2)continue;
        race.box(polar(t,12.24f,5.97f),{.44f,.62f,.52f},f.cast,rz(t));
        race.beam(polar(t,3,4.7f),polar(t,11.25f,4.7f),.37f,.76f,f.truss);
        if(i%4==0){
            for(int sign:{-1,1})race.beam(polar(t,3,4.65f),polar(t+sign*step*1.96f,11.21f,4.65f),.21f,.52f,f.flange);
        }
    }
    a.add(race,a.tilt);
}

void feed(Site& a){
    auto& f=a.f;
    Builder b("Feed horn and Cassegrain subreflector");
    b.tube(z*(vertex-.51f),z*(vertex+.66f),2.41f,f.cast,48);
    b.tube(z*(vertex+.64f),z*(vertex+1.15f),1.9f,f.cream,36);
    b.cone(z*(vertex+.9f),z*(vertex+6.1f),.61f,1.055f,f.panel[7],48,false);
    for(int i=0;i<11;++i){
        float h=vertex+1.3f+i*.46f;
        b.torus(.65f+i*.041f,.055f,f.steel,40,6,move(z*h));
    }
    b.tube(z*(vertex+5.69f),z*(vertex+5.73f),1.023f,f.black,32);
    b.arc(.98f,1.104f,vertex+6,vertex+6.18f,0,tau,f.bolt,48);
    float cap=vertex+21.68f;
    for(int j=0;j<8;++j){
        float rad=3.f*j/8,outer=rad+.375f;
        for(int i=0;i<48;++i){
            auto point=[&](int index,float radius){return polar(index*tau/48,radius,cap-.662f+radius*radius*.074f);};
            b.quad(point(i,rad),point(i+1,rad),point(i+1,outer),point(i,outer),f.panel[(i%8)]);
        }
    }
    b.arc(2.86f,3.065f,cap-.038f,cap+.42f,0,tau,f.truss,48);
    b.tube(z*(cap+.05f),z*(cap+1.2f),1.55f,f.steel,24);
    b.cone(z*(cap+1.19f),z*(cap+1.67f),1.62f,.94f,f.white,24);
    for(int k=0;k<16;++k)b.beam(polar(k*tau/16,1.44f,cap+1.05f),polar(k*tau/16,3,cap+.24f),.124f,.235f,f.cream);
    b.torus(2.95f,.071f,f.cream,64,6,move(z*(cap+1.19f)));
    b.torus(2.95f,.052f,f.steel,64,6,move(z*(cap+.8f)));
    for(int k=0;k<16;++k)b.tube(polar(k*tau/16,2.95f,cap+.26f),polar(k*tau/16,2.95f,cap+1.22f),.044f,f.steel,6);
    a.add(b,a.tilt);
    // Rolled segments of the cover, access hatch, lifting eyes and seal.
    // All of this lives on the secondary's carriage so the support geometry
    // rotates about the trunnions, including the flexible cable returns.
    Builder service("Secondary / rear inspection housing");
    auto axial=[&](float h){return z*(cap+h);};
    service.torus(1.61f,.043f,f.cast,64,6,move(axial(1.191f)));
    service.arc(.919f,1.017f,cap+1.626f,cap+1.737f,0,tau,f.steel,56);
    service.tube(axial(1.659f),axial(1.739f),.926f,f.cold,56);
    service.torus(.689f,.048f,f.cast,48,6,move(axial(1.754f)));
    service.tube(axial(1.726f),axial(1.79f),.668f,f.cream,48);
    service.tube(axial(1.788f),axial(1.81f),.544f,f.steel,40);
    for(int j=0;j<24;++j){
        float az=tau*j/24;
        V p=polar(az,.864f,cap+1.732f);
        service.tube(p,p+z*.044f,.042f,f.cast,6);
        if(j%3==0){
            V e=polar(az,1.618f,cap+1.2f),q=polar(az,.999f,cap+1.655f);
            service.beam(e,q,.044f,.041f,f.flange);
            service.beam(e-z*.71f,e,.04f,.043f,f.steel);
        }
    }
    for(float k:{-1.f,1.f}){
        V p=axial(1.81f)+x*(k*.32f);
        line(service,{p-y*.177f,p-y*.177f+z*.09f,p+y*.177f+z*.09f,p+y*.177f},.028f,f.cast);
        V block=x*(k*.679f)+axial(1.791f);
        service.box(block,{.105f,.314f,.078f},f.steel);
        service.tube(block-y*.139f+z*.018f,block+y*.139f+z*.018f,.039f,f.bolt,8);
    }
    // Secondary alignment jacks between ribs at 120 degree intervals.
    for(int j=0;j<3;++j){
        M tr=move(axial(.39f))*rz(.225f+tau*j/3);
        auto q=[&](float r,float h,float slide=0.f){return tr.point({r,slide,h});};
        service.box(q(2.39f,.05f),{.48f,.483f,.142f},f.cast,tr);
        service.tube(q(2.39f,.1f),q(2.327f,.619f),.124f,f.cold,12);
        service.tube(q(2.334f,.609f),q(2.255f,.778f),.08f,f.bolt,10);
        for(float side:{-.143f,.143f}){
            service.beam(q(2.255f,.768f),q(1.534f,.612f,side),.103f,.094f,f.steel);
            V p=q(2.407f,.232f,side);
            line(service,{p,p+z*.31f,q(2.044f,.942f,side),q(1.747f,.81f,side),q(1.48f,.731f,side)},.033f,f.dark);
        }
    }
    a.add(service,a.tilt,{},2.15f);
    Builder arm("Feed quadrupod / telescoping spar");
    // The feet bear on the eighth structural meridian of each quadrant.
    V hub{2.79f,0,cap+.13f},foot{23.22f,0,surfaceZ(23.22f)-.23f};
    V vector=unit(hub-foot),up=cross(y,vector);
    arm.cone(foot,hub,.238f,.142f,f.steel,10);
    arm.cone(foot,foot+vector*1.06f,.54f,.339f,f.flange,10);
    arm.box(hub,{.86f,.65f,.84f},f.cold);
    for(int j=0;j<10;++j){
        V joint=mix(foot,hub,j*.1f);
        arm.tube(joint,joint+vector*.145f,.31f-.01f*j,f.cream,8);
    }
    for(int dir:{-1,1}){
        V anchor=foot+y*(dir*.93f);
        arm.tube(anchor,foot+vector*4.82f,.111f,f.flange,8);
        arm.box(anchor,{.685f,.262f,.74f},f.cast);
        arm.tube(foot+vector*1.06f,hub+float(dir)*y*1.08f,.043f,f.truss,6);
    }
    U armMesh=a.mesh(arm);
    for(int i=0;i<4;++i)a.s.place(armMesh,rz((6+12*i)*step),a.tilt);
    Builder way("Feed access and waveguide");
    for(float side:{-.28f,.28f})way.tube(foot+up*.35f+y*side,hub+up*.35f+y*side,.053f,f.cream,6);
    for(int i=0;i<67;++i){
        V p=mix(foot,hub,(i+.5f)/67)+up*.35f;
        way.tube(p-y*.31f,p+y*.31f,.031f,f.steel,5);
    }
    for(int j=0;j<4;++j){
        V k=y*(j*.107f-.21f)-up*.225f;
        line(way,{foot-z*.51f+k,foot+vector*.83f+k,hub+k,hub-x*.69f+z*.55f+k},.054f,f.dark);
    }
    a.add(way,a.tilt,rz(-6*step));
}
}
void Site::reflector(){
    facets(*this);lattice(*this);feed(*this);
    Builder conduit("Meridian service ladder");
    for(float h:{-.37f,.37f}){
        line(conduit,{{11.8f,h,4.57f},{12.4f,h,5.58f},{26.92f,h,15.86f},{30,h,18.58f},{32,h,21.68f}},.064f,f.steel);
        line(conduit,{{11.77f,h*2,4.59f},{12.4f,h*2,5.85f},{26.92f,h*2,16.21f},{30,h*2,18.93f},{31.9f,h*2,21.69f}},.081f,f.cast);
    }
    for(int i=0;i<62;++i){
        V k=mix(V{12.4f,0,5.58f},V{26.92f,0,15.86f},(i+.5f)/62);
        conduit.tube(k-y*.39f,k+y*.39f,.04f,f.cream,5);
        if(i%6==0)conduit.tube(k,k+z*1.45f,.074f,f.steel,6);
    }
    add(conduit,tilt,rz(pi*.5f));
    Builder light("Rim aerial");
    float h=surfaceZ(32);
    for(float side:{-.58f,.58f})
        light.tube({side,31.76f,h-.34f},{0,32.8f,h-.34f},.064f,f.flange,7);
    light.tube({0,31.87f,h-.34f},{0,33.01f,h-.34f},.125f,f.truss,9);
    add(light,tilt);obstruction(tilt,{0,33.15f,h-.34f},1.43f,.45f,21);
    for(int dir:{-1,1})obstruction(tilt,{33.f*dir,1.24f,h+.35f},1.07f,.25f+dir*.2f,24);
}
}
