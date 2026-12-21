#include "site.hpp"
#include "engine/geometry/surface.hpp"
namespace astra::north {
namespace {
void vent(Builder& b,M p,float w,float h,const Finishes& f){
    b.box(p.o,{w+.24f,h+.197f,.137f},f.flange,p);
    b.box(p.o+p.z*.084f,{w,h,.12f},f.black,p);
    for(float k=-h*.49f;k<h*.5f;k+=.136f)
        b.box(p.point({0,k,.186f}),{w,.035f,.179f},f.steel,p*rx(.24f));
}
void entrance(Builder& b,M p,const Finishes& f,bool abandoned){
    b.box(p.point({0,1.47f,0}),{2.49f,3.02f,.231f},f.cast,p);
    for(float side:{-1.f,1.f}){
        M m=p*move({side*.532f,1.453f,.14f})*ry(abandoned?side*.157f:0);
        b.box(m.o,{1.034f,2.753f,.133f},abandoned?f.oxide:f.truss,m);
        b.box(m.point({0,-.81f,.14f}),{.91f,.556f,.096f},abandoned?f.cast:f.steel,m);
        window(b,m*move({0,.672f,.064f}),.63f,.73f,1,1,f,f.glass,true);
        line(b,{m.point({-side*.338f,.193f,0}),m.point({-side*.338f,.22f,.242f}),
                m.point({-side*.338f,-.21f,.24f}),m.point({-side*.338f,-.202f,0})},.036f,f.bolt);
    }
    b.box(p.point({0,3.27f,.731f}),{3.78f,.217f,1.74f},f.cut,p);
    b.box(p.point({0,3.476f,.731f}),{3.84f,.19f,1.74f},f.drift,p);
    for(float side:{-1.f,1.f}){
        b.beam(p.point({1.38f*side,2.2f,0}),p.point({1.38f*side,3.26f,1.499f}),.087f,.096f,f.cast);
        b.box(p.point({1.58f*side,1.7f,.05f}),{.492f,.403f,.107f},f.cold,p);
    }
    b.box(p.point({0,3.06f,.771f}),{1.26f,.156f,.219f},abandoned?f.dark:f.lamp,p);
    for(int k=0;k<3;++k){
        b.box(p.point({0,-.098f-.17f*k,1.23f+.196f*k}),{3.42f,.19f,2.48f+.39f*k},f.shutter,p);
        b.box(p.point({0,-.17f*k,2.298f+.391f*k}),{3.45f,.068f,.317f},f.drift,p);
    }
}
void fracture(Builder& b,M face,const Finishes& f,U seed,float h){
    Rng r{seed};V p=face.o;
    for(int i=0;i<9;++i){
        V q=p+face.vec({(r.value()-.52f)*.256f,-h*(r.value()+.48f)*.102f,0});
        b.beam(p,q,.042f-.0027f*i,.022f,f.cut,face.z);
        if(i==2||i==6){
            V t=q+face.vec({(r.value()-.56f)*.82f,-.34f,0});
            b.beam(q,t,.019f,.018f,f.cast,face.z);
            b.beam(t,t+face.vec({.16f,-.34f,0}),.011f,.016f,f.cast,face.z);
        }
        p=q;
    }
}
void plant(Builder& b,V p,const Finishes& f){
    b.box(p+y*.47f,{2.65f,.97f,1.86f},f.truss);
    b.box(p+y*1.02f,{2.7f,.247f,1.97f},f.white);
    vent(b,move(p+y*.49f+z*.935f),2.31f,.67f,f);
    for(float side:{-1.f,1.f}){
        V q=p+x*(.68f*side)-z*.07f;
        b.tube(q+y*.94f,q+y*1.82f,.32f,f.steel,10,false);
        b.cone(q+y*1.67f,q+y*1.78f,.46f,.199f,f.cast,10);
        b.cone(q+y*1.75f,q+y*1.91f,.47f,.16f,f.drift,10);
    }
    b.box(p-x*2.74f+y*.64f,{3.34f,.73f,.661f},f.cold);
    for(int j=0;j<5;++j)b.box(p-x*(1.49f+.71f*j)+y*.64f,{.097f,.84f,.74f},f.truss);
    b.box(p-x*4.13f+y*.31f,{.89f,.64f,.819f},f.truss);
}
void facade(Builder& b,M front,int n,int floors,bool ruin,bool doors,const Finishes& f,U seed,bool portico){
    constexpr float width=3.57f,rise=3.77f;
    Rng r{seed};
    for(int k=0;k<n;++k){
        float off=(k-(n-1)*.5f)*width;
        bool blank=doors?k==(portico?n/2:1):k==n/2;
        // The projecting stair volume occupies two otherwise glazed bays.
        bool behindCore=portico&&(k==1||k==2);
        for(int j=0;j<floors;++j){
            M p=front*move({off,.372f+j*rise,0});
            U material=r.value()<.22f?f.stone:f.shutter;
            if(ruin&&r.value()>.66f)material=f.cut;
            float clear=doors?2.811f:2.44f;
            if(blank||behindCore)b.box(p.point({0,1.875f,0}),{width-.059f,3.711f,.179f},material,p);
            else{
                // Deep returns in the precast wall. Each frame sits *inside*
                // the opening and the sill picks up a line of windblown snow.
                float web=(width-.059f-clear)*.5f;
                for(float sign:{-1.f,1.f})
                    b.box(p.point({sign*(clear+web)*.5f,1.875f,-.31f}),{web,3.711f,.8f},material,p);
                b.box(p.point({0,.51925f,-.31f}),{clear,.9995f,.8f},material,p);
                b.box(p.point({0,3.40775f,-.31f}),{clear,.6455f,.8f},material,p);
            }
            b.box(p.point({0,.204f,.14f}),{width-.043f,.393f,.183f},f.plinth,p);
            if(behindCore)continue;
            if(blank&&j==0&&doors){
                entrance(b,p*move({0,.09f,.167f}),f,ruin);
            }else if(blank){
                if(j%2==0)vent(b,p*move({0,1.91f,.121f}),1.51f,1.994f,f);
            }else{
                M pane=p*move({0,2.052f,-.104f});
                float q=r.value();
                U glass=ruin?(q<.63f?f.black:f.glass):(q<.12f?f.glow:q<.46f?f.pane:f.glass);
                window(b,pane,clear,2.066f,doors?4:3,2,f,glass==f.glow?none:glass,false);
                if(ruin){
                    for(int slat=0;slat<(k+j)%5;++slat){
                        M t=pane*move({0,.51f-.506f*slat,.32f})*rz((r.value()-.5f)*.49f);
                        b.box(t.o,{3.04f,.339f,.095f},slat%2?f.twig:f.oxide,t);
                        for(float e:{-1.37f,1.37f})b.tube(t.point({e,0,0}),t.point({e,0,.093f}),.038f,f.steel,6);
                    }
                    if(k%2)b.tri(pane.point({-.58f,1,.093f}),pane.point({-.125f,.351f,.098f}),
                        pane.point({.24f,1,.095f}),f.pane);
                }else if(q<.12f){
                    // A few rooms still in use. Lit rear wall, a fluorescent
                    // trough and cabinet silhouettes at different depths.
                    b.box(pane.point({0,0,-.473f}),{clear,2.066f,.062f},f.glow,pane);
                    b.box(pane.point({0,.811f,-.24f}),{1.853f,.116f,.221f},f.steel,pane);
                    b.box(pane.point({0,.742f,-.227f}),{1.761f,.036f,.198f},f.lamp,pane);
                    float side=k%2?1.f:-1.f;
                    b.box(pane.point({side*.72f,-.682f,-.274f}),{.64f,.702f,.312f},f.truss,pane);
                    for(int h0=0;h0<5;++h0)
                        b.box(pane.point({side*.723f,-.422f-.128f*h0,-.105f}),{.569f,.028f,.031f},f.cast,pane);
                    for(int h0=0;h0<(j+k)%7;++h0)
                        b.box(pane.point({0,.957f-.106f*h0,-.052f}),{clear,.061f,.086f},f.sill,pane*rx(-.35f));
                    b.tube(pane.point({-side*.91f,.98f,-.043f}),pane.point({-side*.91f,-.48f,-.043f}),.011f,f.truss,5);
                }
            }
            if(k%3==0||ruin)fracture(b,p*move({-1.53f,3.5f,.098f}),f,k*766+j+seed,ruin?3.1f:1.22f);
            if(!ruin||k%3)b.box(p.point({-width*.5f,1.871f,.229f}),{.184f,3.722f,.49f},f.sill,p);
        }
        if(k==0||k==n-1||k%5==0){
            V u=front.point({off+1.598f,.482f,.32f});
            float h=rise*floors;
            line(b,{u+front.z*.43f,u+y*.257f,u+y*(h-.21f),u+y*(h+.33f)-front.z*.46f},.091f,ruin?f.cast:f.steel);
            for(int j=0;j<floors*2;++j)b.tube(u+y*(j*1.871f+.5f),u+y*(j*1.871f+.6f),.131f,f.flange,7);
        }
    }
}
}
U Site::building(U parent,M pose,std::string name,int windows,int bays,int levels,bool ruin,U seed,bool portico){
    U block=s.group(name,parent,pose);
    float w=windows*3.57f,d=bays*3.57f,h=levels*3.77f+.377f;
    Builder b(ruin?"Spalled panels":"Precast envelope");
    b.box({0,.054f,0},{w+.49f,1.03f,d+.43f},f.cut);
    b.box({0,h*.5f,0},{w-1.31f,h,d-1.31f},f.cut);
    b.box({0,h+.107f,0},{w+.54f,.22f,d+.54f},f.cut);
    b.box({0,h+.253f,0},{w+.43f,.074f,d+.47f},f.tar);
    b.box({0,h+.402f,0},{w+.376f,.218f,d+.32f},f.snow);
    for(int j=0;j<4;++j){
        M t=ry(j*pi*.5f)*move(z*((j%2?w:d)*.5f));
        float width=j%2?d:w;
        facade(b,t,j%2?bays:windows,levels,ruin,!j,f,seed+j*4391,!j&&portico);
        b.box(t.point({width*.5f-.164f,h*.5f,-.167f}),{.493f,h,.514f},f.cut,t);
        b.box(t.point({0,h+.349f,0}),{width+.39f,.384f,.29f},f.plinth,t);
        b.box(t.point({0,h+.563f,0}),{width+.43f,.078f,.33f},f.drift,t);
    }
    add(b,block);
    Builder roof("Vents / parapet");
    Rng r{seed};
    for(int i=0;i<(ruin?1:windows/3+1);++i)plant(roof,{-w*.5f+5.14f+i*7.29f,h+.45f,d*(r.value()-.5f)*.63f},f);
    for(int i=0;i<87;++i){
        V q{w*(r.value()-.5f),h+.252f,d*.5f+.274f};
        roof.cone(q,q-y*(.071f+sq(r.value())*.92f),.025f+.054f*r.value(),0,f.white,5,false);
    }
    ladder(roof,{w*.5f+.571f,.38f,1.586f},{w*.5f+.571f,h+.48f,1.586f},-z,f,true);
    if(!ruin){
        V p{w*.39f,h+.45f,-d*.25f};
        roof.tube(p,p+y*5.14f,.084f,f.steel,7);
        for(int j=0;j<5;++j){
            V q=p+y*(3.231f+j*.31f);
            roof.tube(q-x*(1.25f-.174f*j),q+x*(1.25f-.174f*j),.029f,f.steel,5);
        }
        for(float k:{-1.f,1.f})roof.tube(p+y*3.06f,p+z*(k*2.686f),.026f,f.truss,4,false);
    }
    add(roof,block);
    return block;
}

void Site::works(){
    U precinct=s.group("Radio astronomy institute",root);
    U lab=building(precinct,move({-54,0,1})*ry(.075f),"West laboratory",8,4,2,false,191);
    U block=building(precinct,move({6.8f,0,-14.5f})*ry(-.081f),"Correlator hall",8,4,2,false,2813,true);
    building(precinct,move({22.4f,0,-1.2f})*ry(-.081f),"Boiler house",4,3,1,false,361);
    building(precinct,move({-43,0,-31})*ry(-.07f),"Workshop",6,3,1,false,817);
    Builder entry("Stair core / brise-soleil");
    entry.box({-7.07f,5.332f,6.909f},{5.41f,10.71f,.612f},f.cut);
    for(float side:{-1.f,1.f}){
        entry.box({-7.07f+side*2.497f,5.332f,8.184f},{.416f,10.71f,2.421f},f.stone);
        entry.box({-7.07f+side*2.12f,5.332f,9.329f},{.452f,10.71f,.206f},f.sill);
    }
    entry.box({-7.07f,.273f,8.184f},{5.4f,.556f,2.437f},f.cut);
    for(int j=0;j<3;++j){
        float base=.554f+3.77f*j,h=j==2?2.435f:3.77f;
        entry.box({-7.07f,base+h*.5f,7.234f},{4.56f,h,.036f},j==1?f.glow:f.truss);
        // Dog-leg flights, staggered landings and arched metal handrails
        // behind the vertical concrete sunshades.
        V low{-8.49f,base,7.773f},high{-5.65f,base+h*.5f,7.773f};
        stair(entry,low,high,.91f,f);
        stair(entry,high+z*1.041f,low+y*h+z*1.041f,.91f,f);
        for(V p:{low,high}){
            float dir=p.x<-7.f?-1.f:1.f;
            entry.box(p+x*(dir*.43f)+z*.522f-y*.075f,{.886f,.15f,2.16f},f.stone);
        }
        entry.box({-7.07f,base+h-.114f,9.316f},{4.32f,.223f,.189f},f.stone);
        window(entry,move({-7.07f,base+h*.5f-.109f,9.349f}),3.81f,h-.223f,6,3,f,none);
        entry.box({-7.07f,base+h-.321f,7.31f},{1.46f,.073f,.11f},j==1?f.lamp:f.white);
    }
    entry.box({-8.92f,10.446f,8.288f},{.887f,.15f,2.16f},f.stone);
    for(int j=0;j<5;++j)entry.box({-9.14f+j*1.036f,5.35f,9.71f},{.176f,10.45f,.722f},f.sill);
    entry.box({-7.07f,10.736f,8.383f},{5.89f,.27f,3.66f},f.cut);
    entry.box({-7.07f,10.946f,8.383f},{5.92f,.16f,3.68f},f.snow);
    entry.box({5.37f,4.31f,8.33f},{17.96f,.307f,2.467f},f.cut);
    entry.box({5.37f,4.5f,8.33f},{18.01f,.093f,2.483f},f.drift);
    for(int j=0;j<6;++j){
        float u=std::clamp((j-1)*3.57f,-3.39f,14.14f);
        entry.box({u,2.06f,9.22f},{.292f,4.19f,.407f},f.shutter);
        entry.box({u,.348f,9.22f},{.437f,.712f,.592f},f.cut);
        entry.box({u,3.991f,8.38f},{.231f,.341f,2.26f},f.stone);
    }
    V m{-7.09f,10.86f,8.1f};
    for(float i:{-.48f,.48f})entry.tube(m+x*i,m+y*7.81f,.069f,f.steel,7);
    entry.tube(m+y*6.69f,m+y*12.53f,.073f,f.cast,7);
    for(int i=0;i<9;++i){
        V q=m+y*(i*.842f);
        entry.tube(q-x*(.49f-.05f*i),q+x*(.49f-.05f*i),.051f,f.truss,6,false);
    }
    for(float k:{-1.f,1.f})entry.tube(m+y*7.66f,m-y*2.34f+x*(k*5.67f)-z*2.1f,.024f,f.steel,5);
    add(entry,block);obstruction(block,m+y*12.739f,.982f,.782f,20);
    Builder stairs("Fire escape");
    for(int i=0;i<2;++i){
        float h=.2f+i*4.17f;
        stair(stairs,{15.49f,h,-4.36f},{15.49f,h+4.17f,2.45f},1.132f,f);
        V p{15.49f,h+4.03f,3.15f};
        stairs.box(p,{2.04f,.28f,1.46f},f.truss);
        rails(stairs,p+V{1,0,-.71f},p+V{1,0,.71f},f);
        rails(stairs,p+V{1,0,.71f},p+V{-1,0,.71f},f);
        if(!i){
            stairs.box({15.214f,4.23f,-.892f},{.869f,.29f,7.92f},f.steel);
            stairs.box({15.49f,4.23f,-4.49f},{2.14f,.29f,1.21f},f.truss);
        }
    }
    for(float j:{-4.79f,3.63f})stairs.beam({16.37f,0,j},{16.37f,8.41f,j},.173f,.182f,f.cast);
    add(stairs,lab);
    Builder gallery("Heated instrument passage");
    gallery.box({-39.74f,1.69f,0},{9.3f,3.63f,3.86f},f.cut);
    gallery.box({-39.74f,3.69f,0},{9.43f,.24f,4.13f},f.snow);
    for(int i=0;i<4;++i)window(gallery,move({-41.17f+1.42f*i,2.173f,1.977f}),1.11f,1.23f,2,1,f,f.pane);
    add(gallery,precinct);
    Builder flue("District heating / brick flue");
    constexpr V stack{24.52f,0,-9.6f};
    s.stack={stack+y*26.12f,.907f};
    flue.cone(stack-y*.54f,stack+y*25.42f,1.327f,.732f,f.cut,26);
    flue.tube(stack+y*25.21f,stack+y*26.17f,.891f,f.cast,26,false);
    flue.tube(stack+y*25.18f,stack+y*25.51f,.814f,f.black,26);
    for(int i=0;i<17;++i){
        float h=i*1.419f+1;
        flue.torus(1.362f-h*.0231f,.065f,f.flange,22,6,move(stack+y*h)*rx(pi*.5f));
    }
    ladder(flue,stack+x*1.64f,stack+y*24.43f+x*1.131f,-z,f);
    flue.arc(.84f,1.684f,23.4f,23.61f,0,tau,f.steel,22,move(stack)*rx(-pi/2));
    flue.torus(1.61f,.04f,f.steel,26,5,move(stack+y*24.49f)*rx(pi*.5f));
    for(int i=0;i<9;++i){
        V p=stack+ground(i*tau/9,1.61f,23.57f);
        flue.tube(p,p+y*.94f,.048f,f.truss,6);
    }
    add(flue,precinct);obstruction(precinct,stack+V{0,24.94f,1.61f},1.01f,.19f,17);
}
}
