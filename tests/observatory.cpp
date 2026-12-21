#include "engine/animation/clearance.hpp"
#include "engine/environment/atmosphere.hpp"
#include "engine/scene/project.hpp"
#include <cstring>
#include <iostream>
#include <set>
using namespace astra;
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F>void rejects(F run){
    try{run();}catch(const std::exception&){return;}
    throw std::runtime_error("Accepted invalid scene or weather");
}
bool same(const M& a,const M& b){
    return len2(a.o-b.o)+len2(a.x-b.x)+len2(a.y-b.y)+len2(a.z-b.z)==0;
}
U find(const Scene& s,const char* name){
    for(U i=0;i<s.groups.size();++i)if(s.groups[i].name==name)return i;
    throw std::runtime_error(std::string("Missing transform ")+name);
}
const Mesh& mesh(const Scene& s,const char* name){
    for(auto& m:s.meshes)if(m.name==name)return m;
    throw std::runtime_error(std::string("Missing asset ")+name);
}
void topology(const Scene& s){
    check(s.paths.size()>=30&&s.meshes.size()>=120&&s.objects.size()>=20000,"Incomplete installation");
    check(s.triangleCount()>1000000&&s.bytes()<(256u<<20),"Geometry was simplified or excessively expanded");
    Size zero=0;
    for(auto& m:s.meshes){
        Size bad=0;
        for(auto& t:m.triangles){
            V a=m.vertices[t.a].p,b=m.vertices[t.b].p,c=m.vertices[t.c].p;
            if(len2(cross(b-a,c-a))<1.e-18f)++bad;
        }
        if(bad)std::cerr<<m.name<<" has "<<bad<<" collapsed triangles\n";
        zero+=bad;
    }
    check(!zero,"Degenerate geometry");
    auto& skin=mesh(s,"Duralumin / individual panels");
    std::set<U> metals;
    for(auto t:skin.triangles)if(s.materials[t.material].finish==Finish::Aluminium){
        metals.insert(t.material);
        for(U id:{t.a,t.b,t.c}){
            auto p=skin.vertices[id].p;
            check(std::abs((p.z-11.8f)-(p.x*p.x+p.y*p.y)/(4*23.68f))<.0076f,"Surface left parabolic profile");
            check(p.x*p.x+p.y*p.y<=1024.01f,"Reflector exceeds rim");
        }
    }
    check(metals.size()>=7&&std::abs(skin.bounds.size().x-64.f)<.03f,"Incomplete reflector");
    check(mesh(s,"Turned head").triangles.size()>2000&&mesh(s,"Windswept chiton").triangles.size()>5000,"Missing sculpture detail");
    check(std::abs(mesh(s,"Sword and open hand").bounds.hi.y-85.f)<.1f,"Sword tip height");
    check(mesh(s,"Tu-95 / pressure hull and lifting surfaces").bounds.size().x>49.9f,"Airframe span");
    check(!mesh(s,"Inert cover / frost-heaved concrete").triangles.empty(),"Empty closure");
    check(!mesh(s,"Paired suspended wire baskets").triangles.empty(),"Missing curtain");
    std::set<U> planes;
    U blades=0,lamps=0;
    for(auto& g:s.groups)if(g.motion.driver==Driver::Rotor){++blades;planes.insert(g.parent);}
    for(auto& o:s.objects)if(o.obstruction){
        ++lamps;
        for(auto& face:s.meshes[o.mesh].triangles)check(s.materials[face.material].finish==Finish::Lens,"Mixed lamp finish");
    }
    check(planes.size()==3&&blades==24&&lamps>=3,"Formation, contra-rotating blades or lamps missing");
    for(U i:s.trails)check(planes.count(i)==1,"Wake has no corresponding airframe");
    std::cout<<s.triangleCount()<<" triangles / "<<s.objects.size()<<" instances / "<<lamps<<" obstruction lights\n";
}
void compare(const Pose& ref,const Pose& pages,bool history){
    check(ref.visible==pages.visible&&ref.levels==pages.levels&&ref.resident==pages.resident&&
          ref.represented==pages.represented&&ref.entered==pages.entered&&ref.evicted==pages.evicted&&
          ref.topologyChanged==pages.topologyChanged,"Page/stream discrepancy");
    for(U i=0;i<ref.draws.size();++i){
        auto& a=ref.draws[i];auto& b=pages.draws[i];
        check(a.mesh==b.mesh&&a.material==b.material&&a.level==b.level&&a.mask==b.mask&&a.tint==b.tint&&
              same(a.world,b.world)&&same(a.inverse,b.inverse)&&(!history||same(a.previous,b.previous))&&
              len2(a.bounds.lo-b.bounds.lo)+len2(a.bounds.hi-b.bounds.hi)==0,"Cached pose changed");
    }
    check(std::memcmp(&ref.air,&pages.air,sizeof(Air))==0,"Weather or wakes changed");
}
void streams(Scene& s){
    Camera cam=s.path("winter").sample(0);
    U root=find(s,"Taiga");
    M before=s.groups[root].local;
    Pose ref,pages;
    for(int i=0;i<40;++i){
        if(i==5)cam.eye.x-=.132f;
        if(i==10)cam.fov+=1;
        if(i==12)cam=s.path("turboprop").sample(.48);
        if(i==16)cam=s.path("winter").sample(0);
        if(i==19)s.groups[root].local.o.x+=.77f;
        if(i==25)s.groups[root].local=before;
        if(i==28)cam=s.path("motherland").sample(0);
        if(i==36)cam=s.path("assembly").sample(.265);
        int cols=i<21?384:620;
        View view(cam,cols,120,1.8f);
        bool cut=!i||i==16||i==27,full=i>=30&&i<34;
        double t=i<20?i*4.:386.+.01*i;
        float bias=i<23?1.f:.7f;
        ref.evaluate(s,view,t,-1,cut,bias,full);
        pages.evaluate(s,view,t,-1,cut,bias,full,60,true);
        compare(ref,pages,true);
        if(i==2||i==22)check(pages.reused>15000,"Stable forest was unnecessarily recomputed");
        if(i==5||i==23)check(!pages.reused,"Used stale view or LOD");
    }
    std::cout<<"Retained pages agree with full evaluation through edits, cuts and LOD transitions\n";
}
void animation(Scene& s){
    State before(s);View fixed(s.path("winter").sample(0),280,90,1.8f);
    View detail(s.path("turboprop").sample(0),280,90,1.8f);
    U tower=find(s,"RT-64"),yaw=find(s,"Azimuth carriage"),tilt=find(s,"Elevation");
    U figure=find(s,"Mamayev hill / The Motherland Calls"),planes=find(s,"High passage");
    U p1=find(s,"Aft rotor"),p2=find(s,"Forward rotor");
    Pose start,later,paused;
    start.evaluate(s,fixed,0);
    later.evaluate(s,fixed,36);
    check(!start.visible.at(planes)&&later.visible[planes]&&later.air.travel.w>0,"Missing or continuous passage");
    V lead=later.groups.at(s.trails[0]).o;
    paused.evaluate(s,fixed,36.01);
    check(std::abs(length(paused.groups[s.trails[0]].o-lead)-1.07f)<.001f,"Wrong translation");
    auto spin=[&](U i){return dot(cross(later.groups[i].x,paused.groups[i].x),later.groups[i].z);};
    check(spin(p1)*spin(p2)<-.1f,"Propeller directions");
    check(same(start.groups[yaw],later.groups[yaw]),"Drive omitted rest period");
    later.evaluate(s,fixed,87);
    check(same(start.groups[figure],later.groups[figure])&&same(start.groups[tower],later.groups[tower]),"Fixed structure moved");
    check(!same(start.groups[yaw],later.groups[yaw])&&!same(start.groups[tilt],later.groups[tilt]),"Drive stalled");
    for(int i=0;i<240;++i){
        float t=i*2.771f;
        auto& pan=s.groups[yaw];
        auto& elevation=s.groups[tilt];
        M turn=pan.local*pan.motion.at(t,-1);
        M pivot=turn*elevation.local*elevation.motion.at(t,-1);
        check(len2(pivot.o-V{0,34,0})<1.e-8f&&dot(pivot.x,turn.x)>.99999f,"Disconnected trunnions");
        check(pivot.z.y>.514f&&pivot.z.y<.565f,"Elevation outside tracking arc");
        auto next=pan.motion.at(t+.1f,-1);
        check(length(next.x-pan.motion.at(t,-1).x)<.0006f,"Abrupt slew");
    }
    for(auto& v:{fixed,detail})for(float seconds:{1.f,9.f,22.f,59.f,120.f,3600.f}){
        start.evaluate(s,v,0,0,true,1,false,seconds);
        later.evaluate(s,v,seconds,1,true,1,false,seconds);
        // Page counters track residency before this evaluation, not animation.
        start.entered=later.entered;start.evicted=later.evicted;start.topologyChanged=later.topologyChanged;
        compare(start,later,true);
    }
    s.climate.tracking=s.climate.vegetation=s.climate.beacons=s.climate.traffic=false;
    start.evaluate(s,fixed,0);
    later.evaluate(s,fixed,36);
    for(U i=0;i<s.objects.size();++i)if(s.objects[i].obstruction)
        check(!later.draws[i].tint,"Disabled lamp still lit");
    check(!later.visible[planes]&&same(start.groups[tilt],later.groups[tilt]),"Weather controls");
    later.evaluate(s,detail,36);
    check(later.visible[planes],"Mounted inspection hidden by schedule");
    for(U i=0;i<s.objects.size();++i)if(s.groups[s.objects[i].group].motion.driver==Driver::Rotor)
        check(!later.draws[i].level,"Partial propeller detail in moving study");
    s.speed=.5f;
    later.evaluate(s,fixed,72,.75f,true,1,false,120);
    check(later.air.clock.xyz.z==60&&later.air.clock.xyz.x==45,"Loop ignores time scale");
    s.speed=0;
    start=Pose{};later=Pose{};
    start.evaluate(s,detail,100,.25f,true);later.evaluate(s,detail,77200,.82f,true);
    compare(start,later,true);before.restore(s);
    check(!Passage::sample(s.climate,0,.6f,21).visible&&Passage::sample(s.climate,0,.6f,60).visible,"Short passage");
    check(Passage::sample(s.climate,36+s.climate.interval,-1,60).visible,"Passage interval");
}
void medium(const Scene& s){
    using namespace exterior;
    Climate weather=s.climate;
    V point{0,4,71},ray=unit(V{.2f,.1f,-1});
    auto air=Air::sample(weather,12,-1,120,1);
    check(air.active()&&air.medium.xyz.y==weather.snow&&air.clock.w==weather.steps,"Air upload");
    V dark=atmosphere(air,point,ray,1,V(0),.004f,.7f);
    V mist=atmosphere(air,point,ray,509,V(0),.004f,.7f);
    check(peak(dark)<.001f&&mist.x>dark.x+.01f,"Missing depth attenuation");
    U taps=0,queries=0;
    auto behind=atmosphere(air,point,ray,509,V(0),.004f,.7f,1.f,taps,[&](V p,V d,float reach){
        check(valid(p)&&valid(d)&&std::abs(length(d)-1)<.0001f&&reach>0,"Shadow probe");
        ++queries;return false;
    });
    check(taps==queries&&taps==2&&peak(behind)<peak(mist)*.88f,"Missing volumetric shadow");
    auto clouds=air;clouds.medium.xyz.y=0;
    for(float h:{3.f,122.f,257.f,411.f})for(float band:{-.015f,.0f,.015f}){
        auto at=[&](float y0){return atmosphere(clouds,{0,h,131},unit({.6f,y0,-.8f}),farClip,V(1),.003f,.7f);};
        check(length(at(band-.000001f)-at(band+.000001f))<.002f,"Grazing ray seam");
    }
    check(!crystals(air,point,ray,.5f,.01f,1.57f,.97f,1u),"Flake in front of near plane");
    check(iceFinish(V(.13f),{0,1,0},point,point,51,U(Finish::Iron)).x>
          iceFinish(V(.13f),{0,-1,0},point,point,51,U(Finish::Iron)).x,"Inverted rime");
    float power=0;
    for(float span:{.7f,25.f,120.f,3600.f}){
        Air a=Air::sample(weather,0,0,span,1);
        Air b=Air::sample(weather,0,1,span,1);
        for(int j=0;j<2048;++j){
            V direction=unit(V{uniform(3*j)-.5f,uniform(3*j+1)-.5f,uniform(3*j+2)-.5f});
            float x=crystals(a,point,direction,72,.007f,1.57f,.97f,1);
            float y=crystals(b,point,direction,72,.007f,1.57f,.97f,1);
            check(std::isfinite(x)&&x==y,"Snow seam");power+=x;
        }
    }
    check(power>1,"Missing snowfall");
    for(double t:{-7201.,0.,899.999,900.001,48151.,90000000.}){
        auto a=Air::sample(weather,t,-1,60,1);
        for(V d:{V{1,0,0},V{0,1,0},V{0,0,-1},V{0,-1,0}})
            check(valid(atmosphere(a,point,d,farClip,V(1),.004f,.72f)),"Invalid medium");
    }
    weather.steps=49;rejects([&]{weather.validate();});
    weather=s.climate;weather.fog=-.1f;rejects([&]{weather.validate();});
}
void framing(const Scene& s){
    // Project the actual authored tip and the feet, not an approximate
    // sphere. A collision-free dolly can still lose the sword above frame.
    Pose pose;pose.evaluate(s,View(s.paths.front().sample(0),384,120,1.8f),0);
    V tip,foot;
    bool sword=false,robe=false;
    for(auto& d:pose.draws){
        auto& m=s.meshes.at(d.mesh);
        if(m.name=="Sword and open hand"){
            auto edge=std::max_element(m.vertices.begin(),m.vertices.end(),[](auto& l,auto& r){return l.p.y<r.p.y;});
            tip=d.world.point(edge->p);sword=true;
        }
        if(m.name=="Windswept chiton"){foot=d.world.point({});robe=true;}
    }
    check(sword&&robe,"Framing anchors missing");
    for(auto name:{"barrow","motherland","winter","road","trellis"}){
        float margin=1;
        auto& camera=s.path(name);
        for(int i=0;i<=144;++i){
            View v(camera.sample(i/144.),384,120,1.8f);
            for(auto p:{tip,foot}){
                auto q=v.project(p);
                margin=std::min({margin,q.x/v.cols,1.f-q.x/v.cols,q.y/v.rows,1.f-q.y/v.rows});
                check(q.z>0,"Monument lies behind camera");
            }
        }
        std::cout<<name<<" monument margin "<<margin*100<<"%\n";
        check(margin>.026f,"Clipped monument");
    }
}
void roundTrip(const Project& project,const Generator& g,Scene& s){
    State pristine(s);
    s.climate.fog=2.21f;s.climate.steps=5;s.climate.beacons=false;s.climate.interval=600;
    auto mounted=s.path("formation").sample(.27);
    s.paths.push_back({"inspection","In flight",{mounted},60,true,{}});
    s.paths.back().prepare();
    auto saved=project;
    saved.source=serializeProject(project,g,s,pristine,"rt64-test.json","");
    Scene load=compileProject(saved,g);
    check(load.path("inspection").sample(0).inspection==mounted.inspection&&mounted.inspection!=none,"Lost inspection mount");
    check(load.climate.fog==s.climate.fog&&!load.climate.beacons&&load.climate.steps==5&&load.climate.interval==600,"Lost site climate");
    check(load.objects.size()==s.objects.size()&&load.triangleCount()==s.triangleCount(),"Nondeterministic site");
    for(U i=0;i<s.objects.size();++i){
        auto& a=s.objects[i];auto& b=load.objects[i];
        check(a.mesh==b.mesh&&a.group==b.group&&a.id==b.id&&a.tint==b.tint&&same(a.local,b.local),"Unstable site layout");
    }
    s.paths.back().keys[0].inspection=0;
    rejects([&]{s.validate();});pristine.restore(s);
    std::stop_source cancel;cancel.request_stop();rejects([&]{compileProject(project,g,cancel.get_token());});
}
}
int main()try{
    Generator g;
    auto project=readProject("scenes/rt64.json",g);
    auto s=compileProject(project,g);
    topology(s);streams(s);animation(s);medium(s);framing(s);roundTrip(project,g,s);
    auto paths=clearances(s,24,.11f);
    check(paths.size()==s.paths.size(),"Skipped a route");
    for(auto& route:paths)check(route.distance>.11f,"Camera intersects an object");
    std::cout<<"RT-64 generator, media, pose, "<<paths.size()<<" paths and project checks passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
