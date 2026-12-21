#include "apps/app.hpp"
#include "apps/desktop/layout.hpp"
#include "engine/core/performance.hpp"
#include "engine/geometry/builder.hpp"
#include "engine/render/lighting.hpp"
#include <iomanip>
#include <iostream>
#include <limits>
using namespace astra;
namespace {
void check(bool ok,const std::string& why){
    if(!ok)throw std::runtime_error(why);
}
template<class F>void rejected(F&& f,const char* label){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error(std::string("Expected rejection of ")+label);
}
float center(Scene& scene,const Atlas& atlas,Settings settings,V* color=nullptr){
    auto renderer=cpu(scene,2);
    Pose pose;View view(scene.paths[0].keys.front(),9,7,1.63f);pose.evaluate(scene,view,0);
    auto result=renderer->render(pose,{view,view,settings,0,true,true},atlas);
    auto& f=result.features[31];
    check(f.tag.x!=0&&valid(f.radiance.xyz)&&f.normal.w>0,"Lost the probe surface");
    if(color)*color=f.radiance.xyz;
    return luma(f.radiance.xyz);
}
Scene samplePlane(){
    Scene scene;scene.sky=V(0);
    U mat=scene.surface({"Plaster",V(.8f),.67f});
    Builder board("Receiver");board.box({0,0,-.125f},{12,12,.25f},mat);scene.place(scene.asset(board.take()));
    scene.lights.push_back({"Key",LightKind::Point,{18,9,4},{1,0,1}});
    scene.paths.push_back({"center","Test",{{{0,0,3},{0,0,0},{0,1,0},38}},10,true,{}});
    scene.paths.back().prepare();scene.assignIds();scene.validate();return scene;
}
void direct(const Atlas& atlas){
    Settings s;s.samples=1;s.integrator=Integrator::Direct;s.fixedNoise=true;
    Scene w=samplePlane();V c;
    float nearLight=center(w,atlas,s,&c);
    check(c.z>.01f&&std::abs(c.x/c.y-2)<.002f&&std::abs(c.y/c.z-2.25f)<.002f,"Incorrect light color");
    w.lights[0].position*=2;
    float farLight=center(w,atlas,s);
    check(std::abs(nearLight/farLight-4)<.001f,"Point source inverse square falloff");
    w.lights[0].kind=LightKind::Spot;w.lights[0].direction={1,0,1};
    check(center(w,atlas,s)==0,"Spot leaks outside cone");
    w.lights[0].direction={-1,0,-1};check(center(w,atlas,s)>.9f*farLight,"Spot center dark");
    w.lights[0].kind=LightKind::Point;
    Builder box("Occluder");box.box({1,0,1},{.3f,.5f,.4f},0);
    w.place(w.asset(box.take()));w.assignIds();
    float shadow=center(w,atlas,s);s.shadows=false;
    float visible=center(w,atlas,s);
    check(shadow<1.e-6f&&std::abs(visible-farLight)<1.e-5f,"Shadow test failed");
    std::cout<<"Point ratio "<<nearLight/farLight<<", shadow "<<shadow<<", bypass "<<visible<<"\n";
}
void mirror(const Atlas& atlas){
    auto room=studio(true);room.sky=V(0);room.lights.clear();
    Settings s;s.samples=1;s.fixedNoise=true;s.integrator=Integrator::Direct;
    float matte=center(room,atlas,s);
    s.integrator=Integrator::Reflection;s.bounces=2;
    float reflected=center(room,atlas,s);
    check(matte==0&&reflected>7,"Offscreen light missing from mirror");
    room.materials[2].roughness=.99f;
    check(center(room,atlas,s)<.05f*reflected,"High roughness failed to attenuate reflection");
    std::cout<<"Offscreen emitter reflected luminance "<<reflected<<", direct "<<matte<<"\n";
}
void brdf(){
    V n{0,1,0};
    for(float rough:{.025f,.05f,.34f,.87f,1.f})for(float metal:{0.f,.75f,1.f}){
        for(int i=-40;i<=40;++i)for(int j=0;j<32;++j){
            auto v=unit(V{float(i),i?.012f:1.f,0});
            auto l=unit(V{std::cos(j*.25f),j*.003f,std::sin(j*.25f)});
            auto v1=evaluateBrdf({.92f,.6f,.22f},metal,rough,n,v,l);
            auto v2=evaluateBrdf({.92f,.6f,.22f},metal,rough,n,l,v);
            check(valid(v1.value)&&std::isfinite(v1.pdf)&&v1.pdf>=0&&-peak(-v1.value)>=0,"Nonfinite or negative BSDF");
            check(length(v1.value-v2.value)<.001f*(1+length(v1.value)),"BSDF not reciprocal");
        }
    }
    auto sharp=evaluateBrdf(V(.7f),.95f,.1f,n,n,n);
    auto broad=evaluateBrdf(V(.7f),.95f,.8f,n,n,n);
    check(sharp.value.x>broad.value.x*30,"GGX highlight should broaden");
}
void lightSampling(){
    Pose pose;pose.lights.push_back({"Sun",LightKind::Sun});
    for(int i=0;i<260;++i){
        float t=tau*i/260;
        pose.lights.push_back({"Lamp "+std::to_string(i),LightKind::Point,V(50),polar(t,400)});
    }
    LightTable table;table.build(pose);
    check(table.suns==1&&table.nodes.size()==519,"Invalid light tree");
    V p{401,0,0};
    double mass=0,nearMass=0;
    for(U j=1;j<table.entries.size();++j){
        auto sample=table.pick(p,0,j);
        check(sample.index==j&&sample.mass>0,"Zero-probability light");
        mass+=sample.mass;
        if(length(table.entries[j].light.position-p)<2)nearMass=sample.mass;
    }
    std::cout<<"Light tree mass "<<mass<<" nearest "<<nearMass<<std::endl;
    check(std::abs(mass-1.)<.00001&&nearMass>.71,"Importance weights not spatially normalized");
    for(int i=0;i<4096;++i){
        auto sample=table.pick(p,(i+.5f)/4096);
        check(sample.mass==table.pick(p,0,sample.index).mass,"Inconsistent MIS distribution");
    }
    std::cout<<"Nearest of 260 lights carries "<<nearMass<<" of probability mass\n";
}
void convergence(const Atlas& atlas){
    auto room=studio();auto tracer=cpu(room,4);Pose pose;
    View view(room.paths[0].keys[0],30,18,1.47f);pose.evaluate(room,view,0);
    auto image=[&](int spp,U seed){
        Settings cfg;cfg.samples=1;cfg.spp=spp;cfg.bounces=4;cfg.integrator=Integrator::Path;cfg.seed=seed;
        auto frame=tracer->render(pose,{view,view,cfg,0,true,true},atlas);
        check(frame.stats.primary==std::uint64_t(spp*view.cols*view.rows),"Incorrect path count");
        std::vector<float> samples;
        for(auto& v:frame.features){
            check(valid(v.radiance.xyz)&&valid(v.motion.xyz),"Invalid path integrator values");
            samples.push_back(std::log1p(luma(v.radiance.xyz)));
        }
        return samples;
    };
    auto ref=image(256,5123);
    auto error=[&](int n){
        double err=0;
        for(U seed:{22u,41u,80u}){
            auto sample=image(n,seed);
            for(Size i=0;i<sample.size();++i)err+=sq(sample[i]-ref[i]);
        }
        return std::sqrt(err/(3*ref.size()));
    };
    double e1=error(2),e2=error(16),e3=error(64);
    std::cout<<"Independent 256 spp reference, log1p luminance RMSE at 2/16/64 spp "<<e1<<" "<<e2<<" "<<e3<<"\n";
    check(e1>.01&&e2<e1*.7&&e3<e2*.85,"Path estimates not converging");
}
void history(){
    Jobs pool(2);
    View v(Camera{},3,2,1.7f);Settings cfg;cfg.temporal=.9f;
    FrameInput frame{v,v,cfg,2,false,true};
    Feature p;p.tag={4,2,0,0};p.normal={0,0,1,6};p.radiance={V(1.10f),1};p.motion={.5f,.5f,6,5};
    auto probe=[&](Feature prev){
        Feature q=p;q.radiance={V(1),1};q.motion.w=1;
        std::vector<Feature> fresh(6,q),old(6,prev);computeHistory(frame,fresh,old,pool);
        check(valid(fresh[0].radiance.xyz),"Nonfinite history");
        return fresh[0].motion.w>1.001f;
    };
    check(probe(p),"Unchanged ID should accumulate");
    Feature other=p;other.tag.x++;check(!probe(other),"ID disocclusion");
    other=p;other.tag.y++;check(!probe(other),"Surface change");
    other=p;other.normal.w=5.2f;check(!probe(other),"Depth disocclusion");
    other=p;other.normal.xyz={1,0,0};check(!probe(other),"Normal disocclusion");
    other=p;other.radiance.w=.15f;check(!probe(other),"Coverage change");
    frame.settings.reprojection=false;check(!probe(p),"Disabled reprojection");
    frame.settings.reprojection=true;frame.reset=true;check(!probe(p),"Cut leaked history");
}
void lines(const fs::path& file){
    Atlas atlas;atlas.build(file,12,20," /\\");
    View v(Camera{},3,3,1.67f);
    FrameInput input{v,v,Settings{},0,true,false};input.settings.ascii.mapping=Mapping::Shape;
    for(const auto& g:atlas.glyphs){
        Feature f;f.radiance={V(.17f),1};f.normal={0,0,1,5};f.tag.x=1;
        for(int i=0;i<12;++i)f.pattern[i]=std::max(.0001f,.17f+.36f*g.mask[i]);
        auto c=mapCell(1,1,input,std::vector<Feature>(9,f),{},atlas);
        check(code(c)==char(g.base.xyz.x),std::string("Subcell orientation expected ")+char(g.base.xyz.x)+" got "+code(c));
    }
    auto screen=v.project(v.ray(.75f,.7f).d*9);
    check(std::abs(screen.x-.75f)<1.e-4f&&std::abs(screen.y-.7f)<1.e-4f,"Projection round trip");
    check(std::abs(v.halfX/v.halfY-1/1.67f)<1.e-4f,"Cell aspect");
}
void visibility(){
    using namespace astra::layout;
    Bounds left{-2560,-144,2560,1440},primary{0,0,1920,1080},view{-2380,175,1810,910};
    check(coverage(view,primary,left)==0&&coverage(view,left,left)==1,"Wrong monitor obscured");
    check(frameLimit(24,coverage(view,left,left))==0,"Fullscreen did not pause");
    check(frameLimit(24,coverage(left,{-2560,-144,1536,1440},left))==5,"Partial coverage limit");
    check(frameLimit(3,.84f)==3&&frameLimit(18,.2f)==18,"Coverage exceeded requested rate");
    check(wallpaperBudget(18,1,false,false,false,false,false).fps==0,"Wallpaper rendered through fullscreen");
    check(wallpaperBudget(18,.6f,false,false,false,false,false).fps==5,"Wallpaper did not reduce while obscured");
    check(wallpaperBudget(18,.6f,false,false,false,true,false).fps==0,"Strict mode coverage");
    check(wallpaperBudget(18,0,true,false,false,false,true).fps==0,"Display sleep overrides activity");
    check(wallpaperBudget(18,0,false,true,false,true,false).fps==2,"Idle reduction");
    check(wallpaperBudget(18,0,false,false,true,false,false).fps==10,"Power saver");
    check(wallpaperBudget(18,1,false,true,true,true,true).fps==18,"Always-on animation");
    check(fraction(primary,{})==0&&fraction({},primary)==0,"Transient empty monitor");
    check(!reachable(view,primary)&&reachable(view,left),"Saved position reachability");
    auto saved=centered(left,primary);
    check(saved.w==1888&&saved.h==1014&&reachable(saved,primary),"Offscreen restoration");
    Options o;o.dense=true;
    automaticPitch(o,1280,720);check(o.glyphW==5&&o.glyphH==9,"Dense preview resolution");
    o.width=3840;o.height=2160;targetPitch(o);
    check(o.width/o.glyphW==640&&o.height/o.glyphH==216,"4K file inherited preview dimensions");
    o.customPitch=true;o.glyphW=8;o.glyphH=16;targetPitch(o);
    check(o.glyphW==8&&o.glyphH==16,"Lost explicit output pitch");
}
void playback(){
    auto settings=[](std::vector<std::string> args){
        std::vector<char*> argv;for(auto& a:args)argv.push_back(a.data());
        return parse(int(argv.size()),argv.data());
    };
    auto opt=settings({"ascii-render","desktop","--scene","rt64","--wallpaper-mode","--fps","24","--time","72"});
    check(opt.quiet&&opt.wallpaperMode&&opt.fps==24&&!opt.hud&&opt.adaptive,"Explicit wallpaper cap");
    Scene s;
    s.paths.push_back({"wallpaper","Fixed",{Camera{}},120,true,{}});s.paths.back().prepare();
    s.climate.enabled=true;s.climate.interval=429;
    Navigation nav(s,opt);
    check(nav.phase(s,opt)<0&&!Passage::sample(s.climate,nav.time,-1,120).visible,"Wall clock passage frequency");
    nav.time=465;
    check(Passage::sample(s.climate,nav.time,-1,120).visible,"Missing second live passage");
    opt.wallpaperMode=false;
    check(nav.phase(s,opt)<0,"Selected live wallpaper shot ignored interval");
    nav.time=72;opt.loop=true;
    check(std::abs(nav.phase(s,opt)-.6f)<1.e-6f,"Export phase");
    opt.loop=false;s.climate.enabled=false;
    check(nav.phase(s,opt)>=0,"Meridian lost its periodic wallpaper");
    opt=settings({"ascii-render","desktop","--wallpaper-mode"});
    check(opt.fps==18&&opt.adaptive,"Missing wallpaper defaults");
    opt=settings({"ascii-render","desktop","--quiet","--fps","16"});
    check(opt.fps==16,"Overrode requested quiet frame rate");
}
void authoring(){
    Project file;file.base="studio";Generator gen;
    auto w=compileProject(file,gen);State pristine(w);
    w.objects[0].tint=.58f;w.materials[0].roughness=.37f;w.objects.back().mask=0;
    w.lights[0].power=V(4);w.groups[0].local=move({1,2,3});w.stars=.07f;
    auto key=w.paths.front();key.id="saved";w.paths.push_back(key);
    Options opt;quality(opt,"quality");opt.preset=key.id;
    file.source=serializeProject(file,gen,w,pristine,"test.json",renderSettings(opt));
    auto copy=compileProject(file,gen);
    check(copy.path("saved").id==key.id&&copy.objects[0].tint==.58f&&copy.objects.back().mask==0&&
        copy.lights[0].power.x==4&&copy.materials[0].roughness==.37f&&copy.groups[0].local.o.y==2&&copy.stars==.07f,
        "Stable editor project round trip");
    pristine.restore(w);check(w.paths.size()==1&&w.objects[0].tint==1&&w.objects.back().mask==255,"State restore");
    std::stop_source source;source.request_stop();
    rejected([&]{compileProject(file,gen,source.get_token());},"cancelled generation");
    file.source=R"({"format":"astra.scene","version":1,"base":"studio","groups":[{"id":"bad","parent":"missing"}]})";
    rejected([&]{compileProject(file,gen);},"unknown parent");
    float nan=std::numeric_limits<float>::quiet_NaN();
    rejected([&]{View view(Camera{},3,3,nan);(void)view;},"invalid cell aspect");
    Settings s;s.ascii.edges=nan;rejected([&]{s.validate();},"nonfinite mapping");
    w.meshes[0].vertices[0].t.xyz.x=nan;rejected([&]{w.validate();},"corrupt tangent");
    w.meshes[0].vertices[0].t.xyz.x=1;w.meshes[0].triangles[0].a=none;rejected([&]{w.validate();},"corrupt index");
}
void lod(){
    Scene w=samplePlane();auto& o=w.objects[0];o.minFootprint=10;
    Pose pose;
    auto visible=[&](float projected,bool reset){
        auto cam=w.paths.front().keys[0];
        cam.ortho=length(w.meshes[0].bounds.size())*50/projected;
        View v(cam,100,50,2);pose.evaluate(w,v,0,-1,reset);
        return pose.draws[0].mask!=0;
    };
    check(visible(12,true)&&visible(9,false)&&!visible(8,false)&&!visible(10.5f,false)&&visible(12,false),"LOD lacks hysteresis");
    Governor g;Settings settings;settings.samples=12;
    for(int i=0;i<300;++i)g.update(100,16);
    check(g.tier()==5&&g.effective(settings,4).samples==4,"Adaptive bounds");
    for(int i=0;i<1000;++i)g.update(2,16);
    check(g.tier()==0&&g.effective(settings,4).samples==12,"Adaptive recovery");
    // A stationary optical view used to switch repeatedly between 36 and
    // 6 paths per character, throwing away accumulated detail on each cut.
    settings.spp=3;
    int switches=0;
    for(int i=0;i<1800;++i){
        auto q=g.effective(settings,2,true);
        q.validate();
        switches+=g.update(1.0+.5*q.samples*q.spp,14);
    }
    auto held=g.effective(settings,2,true);
    check(switches==1&&g.tier()==1&&held.samples==12&&held.spp==2,"Optical budget hunts near the target");
    // A doubling in ray count can put the cheaper tier below the old 62%
    // threshold while there is still too little headroom for twice the work.
    switches=0;
    for(int i=0;i<1200;++i){
        auto q=g.effective(settings,2,true);
        switches+=g.update(.65*q.samples*q.spp,14);
    }
    check(switches==1&&g.tier()==2&&g.effective(settings,2,true).samples==12,"Optical recovery overshoot");
    for(int i=0;i<500;++i){g.effective(settings,2,true);g.update(2,14);}
    check(g.tier()==0&&g.effective(settings,2,true).spp==3,"Optical recovery");
    for(int paths:{1,2,3,12})for(int positions:{1,2,4,6,12}){
        settings.spp=paths;settings.samples=positions;
        int prior=paths*positions;
        for(int tier=0;tier<=5;++tier){
            g.reset(tier);
            auto q=g.effective(settings,4,true);
            q.validate();
            check(q.samples>=std::min(4,positions)&&q.spp*q.samples<=prior,"Optical sampling bounds");
            prior=q.spp*q.samples;
        }
    }
    g.reset(1);settings.spp=3;settings.samples=12;
    auto opaque=g.effective(settings,2);
    check(opaque.samples==6&&opaque.spp==1,"Opaque adaptive preset changed");
}
}
int main()try{
    fs::path file="assets/fonts/JetBrainsMono-ExtraBold.ttf";
    Atlas atlas;atlas.build(file,8,14,Options{}.ramp);
    std::cout<<std::setprecision(7);
    direct(atlas);mirror(atlas);brdf();lightSampling();convergence(atlas);
    history();lines(file);authoring();playback();visibility();lod();
    std::cout<<"Photometry, sampling, history, orientation, persistence and LOD passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
