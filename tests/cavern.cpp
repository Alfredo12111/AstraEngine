#include "engine/geometry/geology.hpp"
#include "engine/geometry/mineral.hpp"
#include "engine/render/cpu/bvh.hpp"
#include "engine/render/optics.hpp"
#include <cstring>
#include <iostream>

using namespace astra;
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F run){
    try{run();}catch(const std::exception&){return;}
    throw std::runtime_error("Invalid input was accepted");
}
void interfaces(){
    using namespace astra::optics;
    V n{0,1,0};
    auto perpendicular=snell(-n,n,1,1.5f);
    check(std::abs(perpendicular.fresnel-.04f)<1.e-6f&&length(perpendicular.transmitted+n)<1.e-6f,"Dielectric F0");
    V d{.6f,-.8f,0};
    auto a=snell(d,n,1.f,1.5f),b=snell(-a.transmitted,-n,1.5f,1.f);
    check(std::abs(a.transmitted.x-.4f)<1.e-6f&&length(b.transmitted+d)<1.e-6f,"Reciprocal Snell path");
    check(std::abs(a.fresnel-b.fresnel)<1.e-6f&&a.fresnel>perpendicular.fresnel,"Oblique Fresnel");
    auto rgb=spectralFresnel(d,n,1,1.5f,a.fresnel);
    check(rgb.x<rgb.y&&rgb.y<rgb.z&&rgb.y==a.fresnel,"Spectral split");
    auto tir=snell({.8f,-.6f,0},n,1.5f,1);
    check(tir.fresnel==1&&len2(tir.transmitted)==0&&tir.reflected.y>.59f,"Total internal reflection");
    V k{.038f,.024f,.009f};
    V thru=beer(k,39);
    check(thru.x<thru.y&&thru.y<thru.z&&length(thru-beer(k,12)*beer(k,27))<1.e-6f,"Optical depth composition");
}
void water(){
    using namespace astra::optics;
    Spill spill{{3,391,44},{4,1,7},-24};
    V end=spill.impact();
    check(std::abs(end.y+24)<.0002f&&end.z>100&&spill.flight()>9,"Ballistic impact");
    rejects([&]{spill.level=400;spill.flight();});
    Hydrology h;h.enabled=true;
    Waterways basin;
    basin.bounds={-40,40,-20,20};basin.lower=-24;
    basin.impacts[0]={end,30};basin.springs[0]={2,4.1f,1,1.5f};
    h.validate();basin.validate();
    auto frame=[&](double t,float phase=-1){return WaterFrame::sample(h,basin,t,phase,73,1);};
    auto a=frame(0,0),b=frame(73,1);
    check(!std::memcmp(&a,&b,sizeof(a)),"Non-closing animation");
    check(datum(a,{})==0&&datum(a,end)==-24,"Plunge pool elevation");
    check(nearestSpill(a,end).y==30&&humid(a,end)>.99f,"Impact and spray disagree");
    V p{3.31f,0,-7.4f},s{.0007f,0,0},z{0,0,.0007f};
    auto height=[&](V q){return waves(a,q,{},.5f).y;};
    V v=waves(a,p,{},.5f);
    check(std::abs((height(p+s)-height(p-s))/(2*s.x)-v.x)<.003f&&
          std::abs((height(p+z)-height(p-z))/(2*z.z)-v.z)<.003f,"Lake normal and displacement disagree");
    V d=unit({.31f,-.94f,.13f}),q=displaced(a,p,d,50,.5f,{});
    check(std::abs(q.y-height(q))<.0002f,"Optical surface refinement");
    auto c=frame(.49);
    check(length(waves(c,p,{},.5f)-v)>.01f,"Frozen waves");
    float age=c.packets[0].xyz.z;
    check(age>0&&age<1.5f&&len2(capillaryRings(c,{2+1.57f*age,0,1},.02f))>.001f,"Drip and ripple clock");
    float difference=0;
    for(int i=-20;i<=20;++i){
        V pos{float(i),-35,3},light=unit({1,2,3});
        auto focus=[&](const WaterFrame& w){return caustic(w,pos,light,0,.33f);};
        difference+=std::abs(focus(c)-focus(a));
    }
    check(std::isfinite(difference)&&difference>.3f,"Stationary caustics");
    // Dense spray near the foot of a fall can approach full coverage.
    // It must never amplify light or leave negative path throughput.
    auto torrent=a;torrent.budget.w=3;
    OpticalHit froth{};froth.kind=U(Finish::Froth);froth.v=9;
    froth.n=V(0,0,1);froth.base=V(1);
    OpticalLight key{};key.axis=V(0,1,0);key.flux=V(1);
    float brightest=0;
    for(int i=0;i<160;++i){
        froth.u=i*1.4f;
        float alpha=-1;
        V colour=whitewater(froth,torrent,key,end,-froth.n,1,1,alpha);
        check(valid(colour)&&alpha>=0&&alpha<=1,"Invalid spray opacity");
        brightest=std::max(brightest,alpha);
    }
    check(brightest>.99f,"Spray coverage probe missed the dense core");
    OpticalHit cap{};cap.n=V(0,-1,0);cap.emit=V(.2f,.44f,.22f);cap.v=.64f;
    auto glow=[&](float azimuth,float cone,float power){
        auto f=a;f.budget.xyz.z=power;cap.u=azimuth;
        return luminescence(cap,f,key,{},-cap.n,0,0,0,1,cone);
    };
    check(len2(glow(0,.001f,0))==0,"Dark colony produced light");
    check(len2(glow(0,.001f,1))>len2(glow(pi/23.f,.001f,1)),"Gills lost relief");
    check(len2(glow(0,.12f,1)-glow(pi/23.f,.12f,1))<.0001f,"Distant gills alias");
    h.flow=0;
    check(len2(waves(frame(8136),p,{},0)-waves(frame(0),p,{},0))==0,"Paused water moved");
    h.falls=0;h.ripples=0;
    check(humid(frame(2),end)==0&&len2(waves(frame(2),end,{1,2,3},0))==0,"Disabled effects");
    rejects([&]{h.steps=49;h.validate();});
    rejects([&]{basin.springs[1]={2,-30,1,2};basin.validate();});
}
void minerals(){
    for(auto habit:{geo::Habit::Quartz,geo::Habit::Blade,geo::Habit::Spar,geo::Habit::Splinter}){
        geo::Mineral mineral{habit,0,1,3261};
        auto fine=mineral.grow("test",2),coarse=mineral.grow("test",0);
        check(fine.triangles.size()>coarse.triangles.size()*2,"Missing mineral LOD");
        unsigned interior=0;
        for(auto t:fine.triangles){
            auto a=fine.vertices[t.a],b=fine.vertices[t.b],c=fine.vertices[t.c];
            if(t.material==1){++interior;continue;}
            V n=unit(cross(b.p-a.p,c.p-a.p));
            check(dot(n,a.n)>.99f&&dot(n,a.p-V{0,0,.5f})>0,"Inverted optical boundary");
            for(auto& v:fine.vertices)check(dot(n,v.p-a.p)<.003f,"Chip or internal sheet outside hull");
        }
        check(interior>20,"Missing cleavage planes");
        geo::HeightQuery column(fine,{});
        V start{},top{};
        check(column.project(start,true)&&column.project(top)&&top.y>start.y+.6f,"Rock contact projection");
        V outside{20,0,30};
        check(!column.project(outside),"Miss projected onto an unrelated rock");
    }
}
void structure(const Scene& s){
    check(s.usesOptics()&&s.hydrology.enabled&&!s.climate.enabled&&s.paths.size()>=24,"Cavern metadata");
    check(s.triangleCount()>2400000&&s.objects.size()>24000&&s.bytes()<(240u<<20),"Unexpected geometry budget");
    for(auto& instance:s.objects){
        auto object=instance;
        if(!object.mask)continue;
        object.setVisible(false);object.setVisible(false);
        check(!object.mask,"Hidden geometry remains visible");
        object.setVisible(true);object.setVisible(true);
        check(object.mask==instance.mask,"Showing geometry corrupted a ray mask");
    }
    std::array<Size,23> faces{};
    Aabb extent;
    for(auto& m:s.meshes){
        for(auto& t:m.triangles){
            auto a=m.vertices[t.a].p,b=m.vertices[t.b].p,c=m.vertices[t.c].p;
            if(!(len2(cross(b-a,c-a))>0))throw std::runtime_error("Collapsed triangle in "+m.name);
            ++faces[U(s.materials[t.material].finish)];
        }
        if(m.bounds.size().x>extent.size().x)extent=m.bounds;
    }
    check(extent.size().x>9000&&extent.size().y>1300,"Enclosure lost its scale");
    for(auto type:{Finish::Crystal,Finish::Cleavage,Finish::Pool,Finish::Cascade,Finish::Froth,Finish::Microbe,Finish::Runoff})
        check(faces[U(type)]>10,"Missing surface class");
    for(auto v:s.waterways.impacts)check(v.w>0,"Inactive plunge pool");
    for(auto v:s.waterways.springs)check(v.w>0&&v.xyz.y>0,"Missing spring");
}
// Distance to the nearest triangle cannot tell whether a camera is well
// inside a thick pillar. Count exit crossings on each closed envelope.
// Ignore the open cave shell, water, draperies and interior fracture fans.
void checkInterior(const Scene& s,const Pose& pose,V eye,const std::string& id){
    for(auto i:pose.resident){
        auto& draw=pose.draws[i];
        auto& b=draw.bounds;
        if(eye.x<b.lo.x||eye.x>b.hi.x||eye.y<b.lo.y||eye.y>b.hi.y||eye.z<b.lo.z||eye.z>b.hi.z)continue;
        auto& mesh=s.meshes[draw.mesh];
        auto& name=mesh.name;
        if(draw.mask!=2&&name!="Jointed scree"&&name!="Laminated terrace"&&name!="Ribbed dripstone"&&
           name!="Gallery chimney"&&name!="Root of the spring"&&name!="Drowned column"&&name!="Undercut buttress")continue;
        V p=draw.inverse.point(eye);
        V d{.17819f,.919973f,-.1249f};
        unsigned crossings=0;
        for(auto t:mesh.triangles){
            if(s.materials[t.material].finish==Finish::Cleavage)continue;
            V a=mesh.vertices[t.a].p,u=mesh.vertices[t.b].p-a,v=mesh.vertices[t.c].p-a;
            V h=cross(d,v),q=cross(p-a,u);
            float det=dot(u,h);
            if(std::abs(det)<1.e-12f)continue;
            float x=dot(p-a,h)/det,y=dot(d,q)/det;
            if(x>=0&&y>=0&&x+y<=1&&dot(v,q)/det>0)++crossings;
        }
        if(crossings%2)throw std::runtime_error(id+" entered "+s.objects[i].id);
    }
}
void routes(const Scene& s){
    Jobs jobs(4);CpuAccel accel(s,jobs);
    View view(s.path("confluence").sample(0),384,120,1.8f);
    Pose pose;pose.evaluate(s,view,0,-1,true,1,true);
    accel.update(pose);
    for(auto& path:s.paths){
        int count=path.keys.size()>1?384:1;
        for(int i=0;i<=count;++i){
            auto camera=path.sample(double(i)/count);
            if(count==1||i%8==0)checkInterior(s,pose,camera.eye,path.id);
            float margin=(count>1?2.f:.23f)*s.metres;
            if(accel.proximity(camera.eye,margin))throw std::runtime_error("Obstructed route "+path.id+" at "+std::to_string(i));
        }
    }
    auto& lake=s.waterways;
    for(auto v:lake.springs){
        V start=v.xyz-V{0,.02f,0};
        auto hit=accel.closest({start,{0,-1,0}},100);
        check(hit&&pose.draws[hit.id].mask==4&&std::abs(hit.t-start.y)<.01f,"Droplet did not reach the pool");
    }
    pose.evaluate(s,view,0,-1,true,1,false,60,true);
    auto active=pose.resident;
    pose.evaluate(s,view,1,-1,false,1,false,60,true);
    check(pose.resident==active&&pose.reused&&active.size()<s.objects.size(),"Unstable retained LOD pages");
    std::cout<<s.objects.size()<<" objects, "<<s.triangleCount()<<" unique triangles, "<<pose.represented<<" active triangles\n";
}
}
int main()try{
    interfaces();water();minerals();
    Generator g;g.seed=761923;
    std::stop_source stop;stop.request_stop();
    rejects([&]{cavern(g,stop.get_token());});
    for(int detail:{2,1,0}){
        g.detail=detail;
        auto scene=cavern(g);
        if(detail==2)structure(scene);
        routes(scene);
    }
    std::cout<<"Cavern reconstruction, camera paths, optics and water passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
