#include "site.hpp"
namespace astra::north {
void rails(Builder& b,V p,V q,const Finishes& f,float height,float spacing){
    float dist=length(q-p);
    if(dist<.05f)return;
    int n=int(std::ceil(dist/spacing));
    for(int i=0;i<=n;++i){
        V a=mix(p,q,float(i)/n);
        b.tube(a,a+y*height,.034f,f.flange,5,false);
    }
    for(float t:{.47f,1.f})b.tube(p+y*(t*height),q+y*(t*height),.036f,f.steel,6,false);
}
void stair(Builder& b,V low,V high,float w,const Finishes& f){
    V delta=high-low,front=unit({delta.x,0,delta.z}),side=cross(y,front);
    M facing{side,y,front,{}};
    int steps=std::clamp(int(std::ceil(std::abs(delta.y)/.184f)),2,200);
    V run=delta/float(steps);
    for(int i=0;i<steps;++i){
        V p=low+run*(i+.5f)+y*(run.y*.5f-.038f);
        b.box(p,{w,.074f,dot(run,front)+.039f},f.steel,facing);
        b.box(p-front*dot(run,front)*.41f+y*.04f,{w,.018f,.063f},f.white,facing);
    }
    for(float s:{-.5f,.5f}){
        V offset=side*(s*w);
        b.beam(low+offset,high+offset,.085f,.23f,f.cast,y);
        rails(b,low+offset,high+offset,f,1.01f,1.4f);
    }
}
void ladder(Builder& b,V low,V high,V side,const Finishes& f,bool guard){
    V rise=high-low,up=unit(rise),out=unit(cross(side,up));
    int count=std::max(2,int(length(rise)/.31f));
    for(float w:{-.32f,.32f}){
        V r=side*w;
        b.beam(low+r,high+r+up*.82f,.049f,.085f,f.steel,out);
        for(int i=0;i<=count;i+=7){
            V c=low+r+rise*(float(i)/count);
            b.beam(c,c-out*.36f,.046f,.06f,f.truss);
        }
    }
    for(int i=0;i<=count;++i){
        V p=mix(low,high,float(i)/count);
        b.tube(p-side*.32f,p+side*.32f,.03f,f.steel,6,false);
    }
    if(!guard||count<11)return;
    for(int i=8;i<=count;i+=3){
        V p=mix(low,high,float(i)/count);
        b.torus(.414f,.027f,f.flange,11,4,{side,out,-up,p},0,pi);
    }
    for(int i=0;i<5;++i){
        V p=(side*std::cos(i*pi/4)+out*std::sin(i*pi/4))*.414f;
        b.tube(low+rise*(8.f/count)+p,high+p,.022f,f.steel,4,false);
    }
}
void window(Builder& b,M t,float w,float h,int nx,int ny,const Finishes& f,U material,bool bars){
    if(material!=none){
        b.box(t.o-t.z*.032f,{w+.165f,h+.143f,.108f},f.dark,t);
        b.box(t.o+t.z*.033f,{w-.013f,h-.035f,.037f},material,t);
    }
    for(int i=0;i<=nx;++i)
        b.box(t.point({w*(float(i)/nx-.5f),0,.087f}),{i==0||i==nx?.083f:.053f,h+.073f,.094f},f.steel,t);
    for(int i=0;i<=ny;++i)
        b.box(t.point({0,h*(float(i)/ny-.5f),.084f}),{w+.071f,.063f,.099f},f.cold,t);
    b.box(t.point({0,-h*.5f-.07f,.113f}),{w+.26f,.119f,.324f},f.sill,t);
    b.box(t.point({0,-h*.5f,.18f}),{w+.21f,.042f,.244f},f.snow,t);
    if(bars)for(float i=.12f;i<w;i+=.172f)
        b.box(t.point({i-w*.5f,0,.157f}),{.024f,h+.06f,.025f},f.cast,t);
}
namespace {
void circular(Builder& b,float radius,float level,int n,const Finishes& f){
    for(float h:{.51f,1.04f})b.torus(radius,.039f,f.steel,n,6,move(y*(level+h))*rx(-pi/2));
    for(int i=0;i<n;++i){
        V p=ground(tau*i/n,radius,level);
        b.tube(p,p+y*1.04f,.042f,f.truss,5,false);
    }
}
void plinthTower(Site& a){
    auto& f=a.f;
    Builder b("Concrete pedestal / instrument tower");
    auto ring=[&](float bottom,float top,float r,U mat){b.tube(y*bottom,y*top,r,mat,72);};
    ring(-3,.55f,12.4f,f.cut);ring(.55f,5.49f,11.74f,f.shutter);
    ring(5.43f,5.86f,12.04f,f.cut);ring(5.86f,6.01f,12.11f,f.snow);
    ring(6,17.95f,9.69f,f.stone);
    ring(16.31f,16.56f,10.31f,f.granite);
    ring(17.08f,17.49f,10.2f,f.shutter);
    ring(17.5f,17.95f,10.56f,f.cast);
    for(int i=0;i<24;++i){
        float ang=i*tau/24;
        M face=ry(ang);
        V out=face.z;
        b.box(out*9.695f+y*11.3f,{.185f,10.61f,.235f},f.sill,face);
        b.box(out*11.72f+y*2.96f,{.191f,4.86f,.28f},f.plinth,face);
        M mid=ry(ang+pi/24);
        if(i%6!=0){
            window(b,move(mid.z*11.766f+y*3.44f)*mid,2.15f,1.92f,3,2,f,(i==4||i==16)?f.glow:f.glass);
            for(float level:{8.39f,12.53f})window(b,move(mid.z*9.691f+y*level)*mid,1.19f,1.81f,2,2,f,f.glass);
        }else{
            b.box(mid.z*11.746f+y*1.89f,{2.31f,3.78f,.232f},f.cast,mid);
            b.box(mid.z*11.91f+y*1.63f,{2.f,3.19f,.11f},f.cold,mid);
            b.box(mid.z*11.975f+y*1.58f,{.053f,3.12f,.035f},f.cast,mid);
            b.box(mid.z*12.61f+y*3.84f,{3.1f,.26f,1.94f},f.sill,mid);
            b.box(mid.z*12.61f+y*4.035f,{3.14f,.143f,1.91f},f.snow,mid);
            b.box(mid.z*12.12f+y*3.5f,{.69f,.112f,.244f},f.lamp,mid);
        }
    }
    // Tall stair glazing, with a tray rising to the azimuth slip ring.
    b.box({0,11.77f,9.747f},{4.2f,11.59f,1.07f},f.sill);
    window(b,move({0,11.54f,10.303f}),2.95f,9.52f,6,12,f,f.pane);
    for(float h:{9.43f,13.19f})b.box({0,h,10.42f},{3.13f,.204f,.13f},f.plinth);
    circular(b,11.99f,6.01f,48,f);
    for(int j=0;j<4;++j){
        float ang=j*pi/2+.359f;
        V m=ground(ang,9.91f,6);
        for(float off:{0.f,.25f}){
            V p=m+ground(ang+pi/2,off,0);
            b.tube(p,p+y*10.33f,.112f,f.pipe,8);
            for(int k=0;k<7;++k)b.tube(p+y*(k*1.45f),p+y*(k*1.45f+.072f),.139f,f.cast,8);
        }
    }
    a.add(b,a.foundation);
    Builder walkway("Outer stairs / slip ring gallery");
    for(int i=0;i<3;++i){
        float h=6.07f+i*3.52f;
        float from=i%2?2.65f:-2.65f;
        stair(walkway,{from,h,11.19f},{-from,h+3.52f,11.19f},1.24f,f);
        V p{-from*1.29f,h+3.42f,11.23f};
        walkway.box(p,{1.63f,.192f,1.78f},f.steel);
        rails(walkway,p+V{-.82f,0,.82f},p+V{.82f,0,.82f},f);
        for(float w:{-.68f,.64f})walkway.beam(p+x*w,p+x*w-y*1.74f-z*2.5f,.149f,.142f,f.truss);
    }
    walkway.arc(9.68f,11.75f,16.42f,16.63f,0,tau,f.steel,72,rx(-pi/2));
    circular(walkway,11.64f,16.63f,48,f);
    ladder(walkway,{10.54f,6.07f,0},{10.54f,16.52f,0},-z,f);
    Rng r{8339};
    for(int i=0;i<145;++i){
        float t=r.value()*tau;
        V p=ground(t,12.04f,5.86f);
        walkway.cone(p,p-y*(.09f+r.value()*.65f),.027f+.074f*r.value(),0,f.white,5,false);
    }
    a.add(walkway,a.foundation);
}
void race(Site& a){
    auto& f=a.f;
    Builder gear("Azimuth ring / geared rim"),turn("Bearing cover and bogies");
    gear.arc(8.99f,10.62f,17.92f,18.42f,0,tau,f.truss,96,rx(-pi/2));
    gear.arc(9.13f,10.49f,18.32f,18.81f,0,tau,f.steel,96,rx(-pi/2));
    for(int i=0;i<192;++i){
        float h=i*tau/192;
        gear.box(ground(h,10.57f,18.59f),{.32f,.35f,.136f},f.cast,ry(-h));
    }
    for(int i=0;i<16;++i){
        float h=i*tau/16;
        turn.tube(ground(h,9.3f,19.22f),ground(h,10.44f,19.22f),.47f,f.flange,12);
        turn.box(ground(h,10.48f,19.31f),{.424f,1.08f,1.42f},f.cream,ry(-h));
        turn.tube(ground(h,10.66f,19.19f),ground(h,10.83f,19.19f),.311f,f.steel,10);
        if(i%4==0){
            turn.box(ground(h,11.17f,19.07f),{1.33f,1.74f,1.86f},f.flange,ry(-h));
            turn.tube(ground(h,11.21f,18.09f),ground(h,11.21f,18.88f),.497f,f.cast,16);
        }
    }
    turn.tube(y*18.52f,y*20.65f,9.41f,f.flange,72);
    turn.tube(y*19.67f,y*20.95f,11.22f,f.cold,72);
    turn.tube(y*20.96f,y*21.16f,11.39f,f.steel,72);
    turn.tube(y*21.17f,y*21.26f,11.31f,f.drift,72);
    turn.tube(y*20.65f,y*26.61f,1.59f,f.steel,24);
    circular(turn,11.08f,21.22f,48,f);
    a.add(gear,a.foundation);a.add(turn,a.yaw);
}

void yoke(Site& a){
    auto& f=a.f;
    Builder cradle("Tapered box girder and trunnion"),rocker("Elevation sectors / ballast"),motors("Outer drive gallery");
    cradle.box({0,22.36f,-.74f},{18.32f,2.01f,10.91f},f.cold);
    cradle.box({0,23.35f,-.74f},{18.75f,.23f,11.25f},f.flange);
    for(float k:{-1.f,1.f}){
        float j=8.1f*k;
        V pivot{j,axis,0};
        for(float side:{-1.f,1.f}){
            V a1{j+side*1.52f,23.25f,-6.17f};
            V a2{j+side*1.52f,23.25f,4.58f};
            V b1{j+side*1.52f,axis+.91f,-1.74f};
            V b2{j+side*1.52f,axis+.91f,1.74f};
            cradle.quad(a1,a2,b2,b1,f.cold);
            for(int i=0;i<=5;++i){
                V p=mix(a1,a2,i*.2f),q=mix(b1,b2,i*.2f);
                cradle.beam(p,q,.126f,.218f,f.steel,x);
                if(i<5)cradle.beam(p,mix(b1,b2,(i+1)*.2f),.074f,.104f,f.truss,x);
            }
            cradle.beam({j,23.51f,side>0?4.48f:-6.13f},{j,axis+.91f,1.69f*side},3.11f,.228f,f.cream,z);
        }
        for(int h=0;h<4;++h){
            float l=23.45f+h*2.56f;
            cradle.box({j,l,mix(-.79f,0.f,h*.233f)},{3.36f,.236f,11.01f-1.62f*h},f.truss);
        }
        cradle.tube(pivot-x*1.65f,pivot+x*1.65f,2.33f,f.cream,36);
        cradle.tube(pivot-x*1.86f,pivot+x*1.86f,1.88f,f.cast,36);
        cradle.tube(pivot-x*2.06f,pivot+x*2.06f,1.32f,f.steel,32);
        for(int i=0;i<24;++i){
            V p=pivot+x*(1.87f*k)+ry(pi/2).vec(polar(i*tau/24,1.59f));
            cradle.tube(p-x*.14f,p+x*.14f,.123f,f.bolt,6);
        }
        for(float h:{23.61f,28.02f,32.01f}){
            float extent=h>30?3.5f:5.54f;
            V p{j+k*2.12f,h,-.75f};
            motors.box(p,{1.67f,.23f,extent*2},f.cast);
            rails(motors,p+x*(.793f*k)-z*extent,p+x*(.793f*k)+z*extent,f);
            for(float offset:{-.85f,0.f,.85f}){
                V end=p+z*(extent*offset)+x*(.592f*k);
                motors.beam(end,end-y*1.32f-x*(2.33f*k),.112f,.123f,f.steel);
            }
        }
        stair(motors,{j+k*2.18f,23.73f,-5.47f},{j+k*2.18f,28.15f,.65f},1.09f,f);
        stair(motors,{j+k*2.18f,28.15f,.65f},{j+k*2.18f,32.12f,-4.17f},1.09f,f);
        for(float z0:{-4.56f,-1.38f,2.65f}){
            motors.box({j,24.8f,z0},{3.7f,2.67f,2.92f},f.cream);
            for(int i=0;i<6;++i)motors.box({j+1.88f*k,24.46f+i*.166f,z0},{.107f,.087f,1.87f},f.cast);
        }
        for(int i=0;i<4;++i){
            float pos=j+1.92f*k,u=-1.61f+i*.229f;
            line(motors,{{pos,23.7f,u-3.45f},{pos,27.2f,u-3.45f},{pos,28.6f,u-2.24f},
                         {pos,31.73f,u-2.24f},{pos,32.67f,u},{pos,33.46f,u}},.084f,f.dark,7);
        }
        float axle=4.47f*k;
        M disc=move(x*axle)*ry(-pi/2);
        rocker.arc(8.25f,10.09f,-.684f,.684f,.89f,4.93f,f.cold,64,disc);
        for(float side:{-.65f,.65f}){
            rocker.arc(8.065f,8.46f,side-.133f,side+.133f,.89f,4.93f,f.truss,64,disc);
            rocker.arc(9.94f,10.32f,side-.139f,side+.139f,.89f,4.93f,f.steel,64,disc);
        }
        for(int i=0;i<=36;++i){
            float t=mix(.89f,4.93f,i/36.f);
            rocker.beam(disc.point(polar(t,8.24f)),disc.point(polar(t,10.24f)),.135f,1.52f,f.flange,x);
            if(i%6==0)rocker.beam(disc.o,disc.point(polar(t,8.75f)),.85f,1.12f,f.cold,x);
        }
        for(float side:{-1.f,1.f})rocker.beam(x*axle,{axle,side*8.34f,4.75f},1.24f,1.65f,f.cream,x);
        rocker.tube(x*(axle-.88f),x*(axle+.88f),2.15f,f.truss,24);
        for(int i=0;i<6;++i)rocker.box({axle,-1.72f+i*.713f,-9.74f},{2.94f,.68f,2.64f},i%2?f.flange:f.cast);
        motors.tube({axle-1.03f,24.56f,-6.49f},{axle+1.03f,24.56f,-6.49f},1.29f,f.truss,22);
        motors.box({axle,23.56f,-6.31f},{2.89f,2.59f,3.19f},f.flange);
    }
    cradle.box({0,22.88f,-7.76f},{10.84f,2.44f,2.93f},f.cold);
    for(int j=0;j<6;++j)window(cradle,move({(j-2.5f)*1.67f,23.02f,-9.263f})*ry(pi),1.32f,1.08f,2,1,f,j==4?f.glow:f.glass);
    rocker.tube(-x*10.32f,x*10.32f,.94f,f.flange,28);
    a.add(cradle,a.yaw);a.add(rocker,a.tilt);a.add(motors,a.yaw);
}
}
void Site::bearings(){plinthTower(*this);race(*this);yoke(*this);}
}
