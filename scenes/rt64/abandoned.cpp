#include "site.hpp"
#include "engine/environment/atmosphere.hpp"
#include "engine/geometry/exterior.hpp"
namespace astra::north {
namespace {
void cap(Site& a,U ruins,const exterior::Fabric& fabric,V off,float turn,U seed){
    auto& f=a.f;Rng r{seed};
    Builder b("Inert cover / frost-heaved concrete");
    fabric.apron(b,{},7,6,2.57f,seed,true);
    auto course=[&](float r0,float r1,float h,float thickness,U mat){
        b.arc(r0,r1,h,h+thickness,0,tau,mat,64,rx(-pi/2));
    };
    b.tube(-y*.291f,y*.442f,6.36f,f.cut,56);
    course(5.46f,6.38f,.4f,.21f,f.stone);
    course(5.49f,5.71f,.607f,.088f,f.oxide);
    course(5.22f,5.451f,.428f,.136f,f.black);
    b.tube(y*.446f,y*1.037f,5.235f,f.cast,64);
    course(5.14f,5.258f,.76f,.248f,f.oxide);
    b.tube(y*.991f,y*1.126f,5.114f,f.cut,64);
    b.cone(y*1.125f,y*1.183f,5.097f,4.914f,f.plough,68);
    course(3.84f,4.134f,1.181f,.036f,f.truss);
    course(4.164f,4.219f,1.181f,.053f,f.oxide);
    for(int k=0;k<32;++k){
        float d=k*tau/32;
        M m=ry(-d);
        V p=ground(d,5.25f,.72f);
        if(k%2==0){
            b.box(p,{.166f,.489f,.326f},f.oxide,m);
            b.tube(p,p+m.x*.141f,.116f,f.bolt,6);
        }
        b.box(ground(d,5.984f,.617f),{.626f,.021f,.059f},f.cut,m);
        V lug=ground(d,3.989f,1.245f);
        b.tube(lug-y*.047f,lug+y*.037f,.076f,f.oxide,6);
        if(k%6==0)b.beam(ground(d,.86f,1.191f),ground(d,3.879f,1.191f),.084f,.038f,f.cut,y);
        if(k%5==1){
            V p1=ground(d,4.91f,1.195f);
            for(int i=0;i<13;++i){
                V p2=p1-m.x*(.135f+r.value()*.271f)+m.z*((r.value()-.491f)*.641f);
                b.beam(p1,p2,.051f,.023f,i%3?f.cast:f.snow,y);
                if(i==3||i==8)b.beam(p2,p2-m.x*.42f+m.z*.389f,.034f,.025f,f.cut,y);
                p1=p2;
            }
        }
    }
    for(float d:{-6.91f,6.91f}){
        V p{d,.327f,-.07f};
        b.box(p,{1.07f,.411f,9.16f},f.cut);
        b.box(p+y*.297f,{.679f,.249f,8.84f},f.oxide);
        b.box(p+y*.469f,{.94f,.097f,8.91f},f.steel);
        for(int j=-6;j<=6;++j){
            b.box(p+z*(j*.67f)+y*.46f,{1.094f,.137f,.17f},f.oxide);
            if(j%5)fabric.drift(b,p+z*(j*.67f)+y*.49f,{.462f,.23f,.49f},.15f,seed+j);
        }
    }
    // A continuous, wind-shaped mantle follows the stepped height field
    // and spills down the leeward edge. Where the deposit thins the actual
    // slab, frost cracks and corroded ring break through the surface.
    float phase=tau*uniform(seed),wind=-2.36f+turn+.73f*uniform(seed+1);
    auto powder=[&](float u,float v){
        float d=tau*u;
        float rad=v<.41f?4.18f*v/.41f:v<.8f?4.18f+(v-.41f)*6.16f:6.5824f+(v-.8f)*10.04f;
        V p=ground(d,rad,0);
        float fine=exterior::field2(4.71f*p.x,3.71f*p.z+phase);
        float sweep=exterior::field2(.76f*p.x+phase,1.539f*p.z+.216f*p.x+.056f*fine);
        float crust=exterior::field2(.27f*p.x-1.26f*phase,.31f*p.z);
        float warp=rad+.041f*(fine-.5f)+.149f*(sweep-.56f);
        float ridge=.62f+.29f*std::cos(d-wind)+.09f*std::cos(3*d-.4f*wind);
        float windward=smooth(.437f,.93f,ridge)*smooth(.21f,.97f,v);
        float depth=(.36f*(sweep-.58f)+.34f*(crust-.531f)+.056f*(fine-.475f));
        float lee=.278f*std::exp(-sq((warp-4.73f)*.86f))+.833f*std::exp(-sq((warp-5.73f)*1.42f));
        float board=1.167f-.661f*smooth(4.99f,5.46f,warp)-.539f*smooth(6.27f,6.571f,warp);
        float drift=.54f*std::exp(-sq((warp-6.71f)*1.28f));
        p.y=board+depth+windward*lee+drift*(.38f+windward)-.46f*smooth(7.37f,8.4f,rad);
        return p;
    };
    b.append(geometry::patch("Spindrift across apron",144,74,true,powder,[&](float u,float v){
        V p=powder(u,v);
        return exterior::field2(p.x*.72f,p.z*.87f)<.32f?f.drift:f.snow;
    }));
    // Deteriorated exterior paint, scale and small icicles below the lip.
    for(int i=0;i<49;++i){
        float d=tau*r.value();
        V p=ground(d,5.234f,1.039f);
        V chord=unit(cross(y,p));
        if(i%4==0)for(int h=0;h<3;++h){
            V pt=p+chord*(h*.103f)+unit(p)*.045f;
            b.cone(pt,pt-y*(.098f+r.value()*.298f)+x*.021f,.029f+r.value()*.027f,.004f,f.white,6);
        }
        float k=(r.value()-.5f)*.46f;
        b.tri(p,p+chord*.083f,p-y*(.089f+.143f*r.value())+chord*k,f.oxide);
    }
    for(int i=0;i<61;++i){
        float d=tau*r.value();
        V p=ground(d,6.589f+2.47f*r.value(),.109f);
        float radius=.041f+.148f*r.value();
        b.cone(p-y*.10f,p+V{.007f,.038f+radius*.36f,.019f},radius,radius*.4f,i%3?f.cut:f.oxide,5);
    }
    a.add(b,ruins,move(off)*ry(turn));
}
}
void Site::cemetery(){
    U yard=s.group("Reserve 12 / closed silo field",root,move({66,0,-86}));
    exterior::Fabric m{f.stone,f.black,f.cut,f.oxide,f.steel,f.cream,f.snow,f.drift,f.glass};
    cap(*this,yard,m,{-4,.16f,3},.101f,3101);
    cap(*this,yard,m,{20,.16f,-9},.17f,2641);
    cap(*this,yard,m,{-15,.18f,-18},-.271f,1574);
    building(yard,move({-24,0,19})*ry(-.066f),"Abandoned concrete shed",4,2,1,true,51);
    Builder concrete("Broken screen walls");
    m.fence(concrete,51,15,3621,true,true);
    add(concrete,yard,move({-36,0,-28})*ry(pi*.5f+pi));
    Builder bars("Perimeter / failed mesh");
    m.fence(bars,63,20,1241,true,false);
    U id=mesh(bars);
    s.place(id,move({-31,0,-31}),yard);
    s.place(id,move({33,0,31})*ry(pi*.5f),yard);
    s.place(id,move({-33,0,-31})*ry(-pi*.5f),yard);
    Builder approach("Forecourt / subsidence");
    for(int i=0;i<18;++i){
        if(i==11||i==12)continue;
        Builder panel("Mesh return");
        m.fence(panel,3.66f,1,712+i*86,true,false);
        approach.append(panel.take(),move({-33.f+3.66f*i,.02f,30.97f}));
    }
    m.apron(approach,{9.1f,.144f,23.21f},3,10,2.11f,651,true);
    m.sign(approach,{-.86f,.093f,12.21f},.26f,true);
    m.sign(approach,{6.44f,.115f,30.65f},-.122f,true);
    m.sign(approach,{19,.131f,2.76f},-.345f,true);
    Builder booth("Empty watch post");
    booth.box({0,.12f,0},{4.81f,.69f,3.76f},f.cut);
    booth.box({0,.99f,0},{3.461f,1.243f,2.66f},f.stone);
    booth.box({0,1.66f,0},{3.622f,.14f,2.728f},f.oxide);
    for(int i=0;i<4;++i){
        M tr=ry(i*pi*.5f);
        float d=i%2?1.62f:1.241f;
        float width=i%2?2.481f:3.24f;
        V q=tr.z*d;
        booth.box(q+y*2.732f+tr.x*(width*.5f),{.193f,2.19f,.186f},f.truss,tr);
        booth.beam(q+y*2.17f-tr.x*(width*.5f),q+y*2.17f+tr.x*(width*.5f),.106f,.087f,f.steel);
        for(int j=-1;j<2;++j){
            V p=q+y*1.69f+tr.x*(j*.684f);
            booth.tube(p,p+y*1.82f,.051f,f.flange,5);
            if(i==0||j==1)booth.tri(p+y*.49f,p+y*(.74f+.37f*uniform(i+311*j)),p+y*.49f-tr.x*.65f,f.pane);
        }
    }
    booth.box(y*3.64f,{3.98f,.206f,3.16f},f.cut,rz(.08f));
    booth.box(y*3.822f,{3.98f,.185f,3.169f},f.snow,rz(.08f));
    booth.beam({1.68f,.76f,.83f},{2.52f,4.56f,.03f},.069f,.103f,f.oxide);
    booth.box({2.491f,4.296f,.141f},{.422f,.25f,.351f},f.cast,rz(-.334f));
    line(booth,{{2.52f,4.49f,.03f},{2.72f,3.673f,.34f},{2.58f,2.52f,.51f},{2.34f,1.73f,.161f}},.03f,f.dark);
    approach.append(booth.take(),move({15.16f,0,26.19f})*ry(-.327f));

    Rng r{35116};
    for(int j=0;j<28;++j){
        V p{r.value()*65-32,0,r.value()*63-31};
        if(std::abs(p.z)<9&&std::abs(p.x)<15)continue;
        if(length(p-V{19,0,-9})<10||length(p-V{-15,0,-18})<10)continue;
        m.drift(approach,p,{1.03f+r.value()*3.77f,.51f+r.value()*.86f,1.137f+r.value()},r.value()*.39f,j+310);
    }
    for(int j=0;j<13;++j){
        V p{24.23f,0,-1.67f+j*1.79f};
        approach.box(p+y*.14f,{1.06f,.457f,1.343f},f.cut,rz(r.value()*.256f));
        if(j%3==1)continue;
        approach.box(p+y*.62f,{.42f,.77f,.527f},f.stone,rz(r.value()*.261f));
        for(float off:{-.105f,.105f}){
            V pt=p+y*.93f+x*off;
            line(approach,{pt,pt+y*.49f,pt+V{.22f,.61f,.21f},pt+V{.44f,.55f,.246f}},.026f,f.oxide,5);
        }
    }
    for(int i=0;i<9;++i){
        V p{-15.591f,.229f,4.192f+i*1.427f};
        approach.tube(p,p+V{.067f,.139f,1.24f},.27f,f.oxide,13,false);
        approach.torus(.27f,.046f,f.cast,12,5,move(p));
    }
    for(int j=0;j<5;++j){
        V p{10.f+j*2.27f,.35f,13.7f+j*1.27f};
        approach.box(p,{2.31f,.22f,1.039f},j%2?f.cut:f.stone,rx((j-3)*.14f)*ry(j*.46f));
        approach.box(p+y*.15f,{2.26f,.123f,1.02f},f.drift,rx((j-3)*.14f)*ry(j*.46f));
        m.drift(approach,p,{2.64f,.42f,.71f},-.31f,j+411);
    }
    for(int i=0;i<7;++i){
        V a{-14.3f+i*1.34f,.861f,15.38f};
        approach.box(a,{1.289f,1.92f,1.17f},f.cut,ry(i*.072f));
        approach.box(a+y*.991f,{1.26f,.174f,1.23f},f.drift,ry(i*.072f));
        for(float d:{-.14f,.216f}){
            V p=a+V{.26f,.92f,d};
            line(approach,{p,p+V{0,.59f,.031f},p+V{.16f,.766f,.023f},p+V{.26f,.633f,.014f}},.039f,f.oxide,6);
        }
    }
    for(int k=0;k<165;++k){
        float angle=tau*r.value();
        V p=ground(angle,9.79f+r.value()*2.48f,.138f)+V{-4,0,3};
        V radius{.121f+r.value()*.421f,.109f+r.value()*.28f,.085f+r.value()*.19f};
        approach.box(p,radius,k%3?f.cut:f.shutter,ry(angle)*rx(.34f*r.value()));
    }
    m.drift(approach,{8.9f,.229f,33.7f},{4.84f,.54f,1.2f},-.17f,139);
    add(approach,yard);
}
}
