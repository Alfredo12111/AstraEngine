#include "engine/render/vulkan/api.hpp"
#include <iostream>
#include <sstream>
#include <cstdlib>

using namespace astra;
namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void compare(const Output& ref,const Output& hw){
    ref.grid.verify();hw.grid.verify();
    auto n=ref.features.size();
    require(n>0&&hw.features.size()==n,"Missing diagnostic buffer");
    Size bad=0,matched=0;double err=0,sum=0;
    for(Size i=0;i<n;++i){
        auto& a=ref.features[i];auto& b=hw.features[i];
        require(valid(b.radiance.xyz)&&valid(b.normal.xyz)&&valid(b.motion.xyz),"Invalid GPU output");
        if(a.tag.x!=b.tag.x||a.tag.y!=b.tag.y||std::abs(a.normal.w-b.normal.w)>.002f*std::max(1.f,a.normal.w)||
           (a.tag.x&&dot(a.normal.xyz,b.normal.xyz)<.995f))++bad;
        err+=length(a.radiance.xyz-b.radiance.xyz);sum+=length(a.radiance.xyz);
        matched+=code(ref.grid.cells[i])==code(hw.grid.cells[i]);
    }
    std::cout<<"Mismatched surfaces "<<bad<<"/"<<n<<", relative HDR L1 "<<err/sum<<", matched ASCII "<<double(matched)/n<<"\n";
    require(sum>.001&&err/sum<.04,"CPU/GPU lighting mismatch");
    require(bad<.015*n,"CPU/GPU primary mismatch");
    require(matched>.91*n,"CPU/GPU glyph mismatch");
    require(ref.stats.primary==hw.stats.primary&&hw.stats.rays>=hw.stats.primary+hw.stats.secondary,"GPU counters");
    require(std::abs(double(ref.stats.secondary)-hw.stats.secondary)<.005*hw.stats.primary+4,"Secondary ray counter mismatch");
}
void exercise(bool mirror,const VulkanOptions& api,const Atlas& atlas){
    Scene scene=studio(mirror);
    Motion m;m.travel={.1f,0,0};scene.objects.back().group=scene.group("Moving emitter",0,{},m);scene.lights[0].parent=1;
    auto reference=cpu(scene,4);auto rt=vulkan(scene,api);
    Settings settings;settings.samples=6;settings.ao=2;
    Camera cam=scene.paths[0].keys[0];
    Pose pose;View last;
    std::vector<Output> results;
    for(U i=0;i<6;++i){
        cam.eye.x+=.015f;
        bool reset=i%3==0;
        settings.ascii.uniformInk=i<3&&!mirror;
        if(i==3){settings.samples=12;settings.spp=2;settings.integrator=Integrator::Path;settings.bounces=3;}
        View view(cam,i<4?92:108,34,1.8f);
        FrameInput f{view,i==0?view:last,settings,i,reset||i==4,true};
        pose.evaluate(scene,view,i*.4,-1,f.reset);
        results.push_back(reference->render(pose,f,atlas));
        rt->submit(pose,f,atlas);last=view;
        if(rt->pending()==3){
            for(U j=i-2;j<=i;++j){
                auto next=rt->take();
                require(next.stats.frame==j,"GPU queue order");
                compare(results[j],next);
            }
        }
    }
    require(!rt->pending(),"Pending GPU work");
}

// The same loop boundary can follow a fresh launch or thousands of TLAS
// refits. Exercise both and compare the packed glyph and ink of every cell.
void circular(const Scene& scene,Renderer& device,Settings q){
    q.spp=3;q.temporal=.72f;q.ascii.bloom=.028f;
    Settings fast=q;fast.spp=1;fast.samples=1;fast.shadows=false;
    fast.ao=0;fast.integrator=Integrator::Direct;
    for(auto [width,height,pitch,line]:std::array<std::array<int,4>,4>{{
        {1920,1080,5,9},{2560,1440,5,9},{3440,1440,5,9},{3840,2160,6,10}}}){
        Atlas type;type.build("assets/fonts/JetBrainsMono-ExtraBold.ttf",pitch,line);
        View cam(scene.path("wallpaper").sample(0),width/pitch,height/line,float(line)/pitch);
        Pose poses;U index=0;
        auto sample=[&](int tick,int mode){
            bool reset=mode==2;
            poses.evaluate(scene,cam,tick/24.,float((tick%2880)/2880.),reset,1,false,120,true);
            return device.render(poses,{cam,cam,mode?q:fast,index++,reset,reset},type);
        };
        auto anchor=sample(2856,2);
        auto zero=sample(0,1);
        auto check=[&](int n){
            auto repeat=sample(2856,2);
            Size diff=0;
            for(Size i=0;i<anchor.grid.cells.size();++i)if(anchor.grid.cells[i]!=repeat.grid.cells[i]){
                if(!diff){
                    auto& a=anchor.features[i];auto& b=repeat.features[i];
                    std::cerr<<"Boundary "<<width<<" at "<<i%cam.cols<<","<<i/cam.cols
                      <<" after "<<n<<" intervening frames. Object "<<a.tag.x<<" / "<<b.tag.x
                      <<", radiance "<<a.radiance.xyz.x<<" / "<<b.radiance.xyz.x
                      <<", cell "<<anchor.grid.cells[i]<<" / "<<repeat.grid.cells[i]<<"\n";
                }
                ++diff;
            }
            if(diff)throw std::runtime_error("Inconsistent boundary in "+std::to_string(diff)+" cells");
            require(sample(2880,1).grid.cells==zero.grid.cells,"Inconsistent first frame after cut");
        };
        if(std::getenv("ASTRA_ANCHOR_SCAN")&&width==1920){
            auto begin=Clock::now();
            Grid prior=anchor.grid;
            bool changed=false;
            int t=0;
            while(ms(begin)<80000.){
                auto rep=sample(2856,2);
                if(rep.grid.cells!=prior.cells){
                    int unequal=0;
                    for(Size i=0;i<prior.cells.size();++i)unequal+=rep.grid.cells[i]!=prior.cells[i];
                    std::cerr<<"Changed at frame "<<t<<", after "<<ms(begin)<<" ms, "<<unequal<<" cells\n";
                    prior=rep.grid;changed=true;
                }
                if(t%1000==0)std::cerr<<"Frame "<<t<<" at "<<ms(begin)<<" ms\n";
                ++t;
            }
            std::cout<<"Anchor scan "<<t<<" identical camera samples, elapsed "<<ms(begin)<<" ms\n";
            require(!changed,"Anchor scan differed");
        }
        if(std::getenv("ASTRA_STRESS_LOOP")&&width==1920){
            // Same queue depth, frame slots and motion as an ordinary export.
            int count=0;
            for(int t=0;t<2904;++t){
                if(device.pending()>=device.slots())device.take();
                int tick=(t+2856)%2880;
                poses.evaluate(scene,cam,tick/24.,float((tick%2880)/2880.),t==0,1,false,120,true);
                device.submit(poses,{cam,cam,q,index++,t==0,false},type);
                count++;
            }
            device.drain();
            check(count);
        }
        for(int stop:{1431,2010,2750}){
            for(int t=stop-24;t<=stop;t+=6)sample(t,0);
            check(5);
        }
        for(int i=2741;i<2880;++i)sample(i,0);
        check(139);
        std::cout<<"Independent circular samples at "<<width<<"x"<<height<<" agree\n";
    }
}

void winter(const VulkanOptions& api){
    Generator g;g.seed=19694;
    Scene scene=observatory(g);
    auto hw=vulkan(scene,api);auto sw=cpu(scene,5);
    Atlas atlas;atlas.build("assets/fonts/JetBrainsMono-ExtraBold.ttf",5,9);
    Pose pose;Settings q;q.fixedNoise=true;q.ao=12;q.samples=12;
    q.ascii.exposure=2.15f;q.ascii.contrast=1.58f;q.skyScale=.764f;q.sunScale=1.06f;
    q.ascii.edges=.47f;
    circular(scene,*hw,q);
    for(auto path:{"winter","trellis","receiver","motherland","portrait","reserve","duga","formation","turboprop","patrol","overlook","motorpool","laboratory","trunnion"}){
        std::cout<<"RT-64 / "<<path<<"\n";
        View view(scene.path(path).sample(.144),156,49,1.8f);
        pose.evaluate(scene,view,36,-1,true,1,false,120,true);
        FrameInput f{view,view,q,0,true,true};
        auto a=sw->render(pose,f,atlas),b=hw->render(pose,f,atlas);
        require(a.stats.resident==pose.resident.size()&&b.stats.resident==a.stats.resident,"Page count mismatch");
        compare(a,b);
    }
    // Keep the stream live through visibility changes, LOD transitions,
    // different frame slots and the return to a previously seen projection.
    View v(scene.path("winter").sample(0),384,120,1.8f);
    FrameInput f{v,v,q,0,true,false};
    auto render=[&](double t,bool reset,float phase,bool cache,float lod=1.f){
        pose.evaluate(scene,v,t,phase,reset,lod,false,60,cache);
        return hw->render(pose,f,atlas).grid.cells;
    };
    auto key=render(36,true,-1,true);
    auto checkPalette=[](auto& cells,bool expectRed){
        Size colored=0;
        for(auto c:cells){
            auto v=rgb(c);
            if(v.x==v.y&&v.y==v.z)continue;
            require(v.x>3*v.y&&v.x>3*v.z,"Unexpected hue in monochrome scene");++colored;
        }
        std::cout<<"Obstruction cells "<<colored<<" / "<<cells.size()<<"\n";
        require(colored<cells.size()/600&&bool(colored)==expectRed,"Unexpected aviation lights");
    };
    checkPalette(key,true);
    // The live inspector uses a different upload path than scene creation.
    // Do an actual edit and restore so every procedural finish, including
    // the colored lens, has to survive the round trip.
    auto saved=scene.materials;
    for(auto& m:scene.materials)if(m.finish==Finish::Aluminium)m.albedo=V(.035f);
    hw->updateMaterials();
    auto darkened=render(36,true,-1,true);
    require(darkened!=key,"Reflector material edit ignored");checkPalette(darkened,true);
    scene.materials=saved;hw->updateMaterials();
    require(render(36,true,-1,true)==key,"Material undo lost outdoor finishes");
    std::cout<<"Vulkan material edit and undo restored all "<<key.size()<<" cells\n";
    for(int i=0;i<12;++i){
        if(i==3)scene.climate.traffic=false;
        if(i==7)scene.climate.traffic=true;
        auto b=render(36,false,-1,true);
        require(pose.reused>15000,"Missing retained pages");
        if(i<3||i>=7)require(b==key,"Stale instance upload");
        else require(b!=key,"Aircraft schedule not applied");
    }
    auto mip=render(36,false,-1,true,.38f);
    require(mip!=key,"Ignored LOD scale");
    require(render(36,true,-1,true)==key,"Failed to restore full view");
    require(render(36,true,-1,false)==key,"Page caching changed ASCII");
    scene.climate.beacons=false;
    auto noRed=render(36,true,-1,true);checkPalette(noRed,false);
    scene.climate.beacons=true;
    auto loop=render(0,true,0,true);
    require(render(60,true,1,true)==loop,"GPU weather loop seam");
    auto live=render(1,true,-1,true);
    scene.climate.snow=0;
    auto dry=render(1,true,-1,true);
    require(live!=dry,"No GPU snowfall");
    scene.climate.fog=0;
    require(render(1,true,-1,true)!=dry,"No GPU fog");
    scene.climate.fog=1;scene.climate.snow=.72f;
    // Compare adjacent frames on the fixed camera. Retaining cloud history
    // should stabilize the sky without freezing the moving snow or the pass.
    struct Delta {double marks=0,ink=0,sky=0,lit=0;};
    auto measure=[&](bool temporal,double t){
        Delta delta;
        Grid prior;
        std::uint64_t total=0,sky=0;
        double mass[127]{};
        for(auto& g:atlas.glyphs)mass[int(g.base.xyz.x)]=g.direction.w;
        View camera(scene.path("winter").sample(0),256,80,1.8f);
        Settings sample=q;
        sample.reprojection=temporal;
        for(int i=0;i<46;++i){
            pose.evaluate(scene,camera,t+i/30.,-1,i==0,1,false,120,true);
            auto out=hw->render(pose,{camera,camera,sample,U(i),i==0,false},atlas);
            if(i>5)for(Size k=0;k<prior.cells.size();++k){
                Cell a=prior.cells[k],b=out.grid.cells[k];
                double left=mass[int(code(a))]*rgb(a).x;
                double right=mass[int(code(b))]*rgb(b).x;
                delta.ink+=std::abs(left-right);delta.lit+=left;
                delta.marks+=code(a)!=code(b);++total;
                if(k<Size(camera.cols)*14){delta.sky+=code(a)!=code(b);++sky;}
            }
            prior=std::move(out.grid);
        }
        delta.marks/=total;delta.ink/=total;delta.lit/=total;delta.sky/=sky;
        std::cout<<(temporal?"Stabilized":"Independent")<<" / t="<<t<<" turnover "<<delta.marks
            <<", upper sky "<<delta.sky<<", mean coverage "<<delta.lit<<", coverage delta "<<delta.ink<<"\n";
        return delta;
    };
    auto still=measure(false,6),steady=measure(true,6),crossing=measure(true,35.4);
    require(steady.marks<still.marks&&steady.sky<still.sky,"Outdoor history failed to stabilize");
    require(steady.ink>0&&steady.ink<.020&&steady.lit>.08&&steady.lit<.48,"Unstable or frozen sky");
    require(crossing.ink>steady.ink,"Passage did not cross camera");
    // Revalidate the three in-flight copies after a topology-changing cut.
    for(int i=0;i<3;++i){
        pose.evaluate(scene,v,36,-1,true,1,false,60,true);
        hw->submit(pose,f,atlas);
    }
    auto first=hw->take();
    for(int i=0;i<2;++i)require(hw->take().grid.cells==first.grid.cells,"In-flight RT-64 instability");
}

void glass(const VulkanOptions& api,const Atlas& atlas){
    // The optical integrator can also be used without the cavern medium.
    // Switch on an ordinary material, retaining the same device and lights.
    Scene s=studio();
    auto sw=cpu(s,3);auto hw=vulkan(s,api);
    View view(s.paths[0].sample(0),96,30,1.8f);
    Settings q;q.fixedNoise=true;
    FrameInput f{view,view,q,0,true,true};
    Pose pose;pose.evaluate(s,view,0,-1,true);
    auto check=[&](){
        hw->updateMaterials();
        auto a=sw->render(pose,f,atlas),b=hw->render(pose,f,atlas);
        compare(a,b);
        return b.grid.cells;
    };
    auto baseline=check();
    auto& surface=s.materials.at(2);
    auto saved=surface;
    surface.metal=0;surface.transmission=.94f;surface.ior=1.56f;
    auto bottle=check();
    require(bottle!=baseline,"Generic transmission did not change the image");
    surface.ior=1.1f;
    require(check()!=bottle,"Generic refractive index did not change the image");
    surface=saved;
    require(check()==baseline,"Material edit failed to restore the opaque integrator");
}
void underground(const VulkanOptions& api){
    Generator g;g.seed=761923;
    Scene scene=cavern(g);
    Atlas atlas;atlas.build("assets/fonts/JetBrainsMono-ExtraBold.ttf",5,9,"",true);
    auto hw=vulkan(scene,api);auto sw=cpu(scene,4);
    Pose pose;Settings q;q.fixedNoise=true;q.ao=4;q.samples=6;
    q.ascii.exposure=3.85f;q.ascii.contrast=1.37f;
    auto render=[&](const char* name,double t,float phase=-1){
        auto& path=scene.path(name);
        View view(path.sample(t/path.seconds),128,40,1.8f);
        pose.evaluate(scene,view,t,phase,true,1,false,73,true);
        FrameInput f{view,view,q,0,true,true};
        auto a=sw->render(pose,f,atlas),b=hw->render(pose,f,atlas);
        std::cout<<"Cavern / "<<name<<" t="<<t<<"\n";
        compare(a,b);
        require(b.stats.secondary>0&&b.stats.resident==pose.resident.size(),"Optical ray or residency counters");
        return b.grid.cells;
    };
    auto first=render("confluence",0,0);
    auto later=render("confluence",5);
    require(first!=later,"Frozen cavern");
    require(first==render("confluence",73,1),"Water, mist or highlights jump at loop seam");
    auto wet=render("veil",21);
    scene.hydrology.falls=0;
    require(wet!=render("veil",21),"Waterfall setting ignored");
    scene.hydrology.falls=1;
    auto forest=render("forest",29);
    scene.hydrology.transparency=0;
    require(forest!=render("forest",29),"Crystal transmission ignored");
    scene.hydrology.transparency=1;
    q.integrator=Integrator::Direct;
    render("spring",14);
    auto luminous=render("foxfire",26);
    scene.hydrology.biology=0;
    require(luminous!=render("foxfire",26),"Emission on the gills did not change");
    scene.hydrology.biology=1;
    q.integrator=Integrator::Path;q.spp=2;
    render("submerged",52);
    render("drift",81);
}
void station(const VulkanOptions& api,const Atlas& atlas){
    Scene scene=orbital({});
    auto hw=vulkan(scene,api);auto sw=cpu(scene,5);
    Pose pose;Settings q;q.fixedNoise=true;
    for(auto path:{"inside-ring","industrial","crossing","exterior","axial-abyss","wallpaper"}){
        std::cout<<"Meridian / "<<path<<"\n";
        Camera cam=scene.path(path).sample(0);
        View view(cam,136,45,1.7f);
        FrameInput f{view,view,q,0,true,true};
        pose.evaluate(scene,view,0,-1,true);
        auto a=sw->render(pose,f,atlas),b=hw->render(pose,f,atlas);
        require(a.stats.resident==pose.resident.size()&&b.stats.resident==a.stats.resident,"Resident set differs");
        compare(a,b);
        if(path==std::string("inside-ring")){
            auto before=b.grid.cells;
            pose.evaluate(scene,view,0,-1,true,1,true);
            auto full=hw->render(pose,f,atlas);
            require(full.stats.resident==scene.objects.size()&&full.stats.resident>b.stats.resident,"Full-residency transition");
            pose.evaluate(scene,view,0,-1,true);
            require(hw->render(pose,f,atlas).grid.cells==before,"Page return changed visible glyphs");
        }
    }
    View camera(scene.path("inside-ring").sample(.11),192,64,1.7f);
    pose.evaluate(scene,camera,4,-1,true);
    q.spp=40;q.samples=12;q.bounces=6;q.integrator=Integrator::Path;q.localLights=2;
    FrameInput costly{camera,camera,q,123,true,true};
    auto a=hw->render(pose,costly,atlas);
    auto b=hw->render(pose,costly,atlas);
    require(a.grid.cells==b.grid.cells&&a.stats.primary==192u*64u*12u*40u,"Chunked trace mismatch");
    q.stopError=.25f;
    auto c=hw->render(pose,{camera,camera,q,0,true,true},atlas);
    require(c.stats.primary<a.stats.primary&&c.stats.primary>=192u*64u*12u*8u,"Adaptive sample limits");
    std::cout<<"Sliced offline pass and adaptive paths "<<a.stats.primary<<" -> "<<c.stats.primary<<"\n";
    auto old=scene.materials.front();
    for(auto& m:scene.materials)m.emission=V(2);
    hw->updateMaterials();
    q.spp=1;q.samples=2;q.integrator=Integrator::Direct;
    auto edited=hw->render(pose,{camera,camera,q,0,true,true},atlas);
    require(old.name==scene.materials.front().name&&edited.grid.cells!=a.grid.cells,"Missing material update");
    compare(sw->render(pose,{camera,camera,q,0,true,true},atlas),edited);
}
}
int main(int argc,char** argv){
    try{
        std::ostringstream adapters;
        try{devices(adapters);}catch(const std::exception& e){std::cout<<e.what()<<"\n";return 77;}
        if(adapters.str().find("Ray queries + acceleration")==std::string::npos){std::cout<<adapters.str();return 77;}
        require(argc>1,"Please pass the shader directory");
        Atlas atlas;atlas.build("assets/fonts/JetBrainsMono-Regular.ttf",10,18);
        VulkanOptions api{argv[1],argc>2&&std::string(argv[2])=="--validation",-1,3};
        exercise(false,api,atlas);exercise(true,api,atlas);station(api,atlas);winter(api);underground(api);glass(api,atlas);
        std::cout<<"GPU and CPU comparison passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
