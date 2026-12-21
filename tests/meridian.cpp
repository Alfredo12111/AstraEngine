#include "engine/animation/clearance.hpp"
#include "engine/render/render.hpp"
#include <iostream>
using namespace astra;
void check(bool x,const char* message){if(!x)throw std::runtime_error(message);}
int main()try{
    auto s=orbital({});s.validate();check(s.paths.size()==6,"Missing camera");
    check(s.meshes.size()>30&&s.objects.size()>1800,"Missing structures");
    auto second=orbital({});check(s.triangleCount()==second.triangleCount(),"Unstable generator");
    for(U i=0;i<s.objects.size();++i){
        auto& a=s.objects[i];auto& b=second.objects[i];
        check(a.name==b.name&&a.mesh==b.mesh&&a.tint==b.tint&&a.group==b.group,"Unstable placement");
    }
    for(auto& mesh:s.meshes){
        for(auto& v:mesh.vertices)check(valid(v.p)&&std::abs(len2(v.n)-1)<.001f&&valid(v.t.xyz),"Invalid normal or tangent");
        for(auto& t:mesh.triangles){
            auto a=mesh.vertices[t.a].p,b=mesh.vertices[t.b].p,c=mesh.vertices[t.c].p;
            if(len2(cross(b-a,c-a))<1.e-14f)throw std::runtime_error("Zero-area triangle in "+mesh.name);
        }
    }
    // A moving car must clear the central support and stay between the end stops.
    int lifts=0;
    for(auto& group:s.groups)if(group.name=="Lift"){
        ++lifts;
        for(int k=0;k<192;++k){
            float p=k/192.f;
            for(float phase:{p,-1.f}){
                auto pos=(group.local*group.motion.at(180*p,phase)).o;
                check(pos.y-51>74&&pos.y==177,"Carriage crosses a support");
                check(pos.x-68>585&&pos.x+68<4600,"Carriage passed rail limit");
                check(pos.z-12>=938,"Carriage intersects track");
            }
        }
    }
    check(lifts==7,"Wrong number of causeways");
    auto& path=s.path("wallpaper");Camera first=path.sample(0),last=path.sample(1);
    check(len2(first.eye-last.eye)==0&&len2(first.target-last.target)==0,"Loop camera seam");
    Pose a,b;View view(first,256,80,1.8f);
    a.evaluate(s,view,0,0,true);b.evaluate(s,view,45,1,true);
    Pose middle;middle.evaluate(s,view,23,.25f,true);
    int varying=0;
    for(U i=0;i<a.draws.size();++i){
        check(a.draws[i].tint==b.draws[i].tint,"Loop tint seam");
        if(a.draws[i].tint!=middle.draws[i].tint)++varying;
        M x=a.draws[i].world,y=b.draws[i].world;
        check(len2(x.o-y.o)+len2(x.x-y.x)+len2(x.y-y.y)+len2(x.z-y.z)==0,"Loop transform seam");
    }
    check(varying>=7,"Expected phased illumination along decks");
    for(U i=0;i<a.lights.size();++i){
        check(len2(a.lights[i].power-b.lights[i].power)==0,"Loop light seam");
        auto id=a.lights[i].emitter;
        if(id!=none)check(len2(a.lights[i].power-s.lights[i].power*a.draws[id].tint)<1.e-8f,"Disk intensity not linked to mesh");
    }
    check(a.levels[0]&&a.levels[1]&&a.levels[2],"All LOD ranges expected");
    check(a.resident.size()+a.levels.back()==a.draws.size(),"Mask and active range disagree");
    check(a.levels.back()>0&&a.entered==a.resident.size(),"Scene did not page in");
    a.evaluate(s,view,0,0,false);
    check(!a.entered&&!a.evicted,"Steady view unexpectedly churns");
    a.evaluate(s,view,0,0,false,1,true);
    check(a.resident.size()==s.objects.size()&&a.entered,"Full quality did not page in");
    a.evaluate(s,view,0,0,true);
    check(a.evicted&&a.resident==b.resident,"Page eviction failed");
    auto t=Clock::now();
    for(auto& clearance:clearances(s,144,.85f))
        std::cout<<clearance.path<<" minimum sampled clearance >= "<<clearance.distance<<" m\n";
    std::cout<<"Took "<<ms(t)<<" ms\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
