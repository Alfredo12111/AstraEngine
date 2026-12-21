#include "engine/core/performance.hpp"
#include "bvh.hpp"
#include "engine/render/lighting.hpp"
#include <cmath>
#include "engine/environment/atmosphere.hpp"
#include "engine/render/optics.hpp"
namespace astra {
namespace {
float powerHeuristic(float p,float q){
    float scale=std::max(std::max(p,q),.000001f);p/=scale;q/=scale;
    return p*p/std::max(p*p+q*q,1.e-20f);
}
struct RowCount {std::uint64_t hits=0,secondary=0;};
struct Tracer {
    const Scene& scene;const Pose& pose;const CpuAccel& bvh;const FrameInput& frame;
    const Settings& cfg;
    const LightTable& lights;
    bool optical;
    V refractive(Ray ray,U seed,Feature& out,bool representative,U& rays,bool& primaryHit,RowCount& counters,float& depth)const{
        optics::OpticalLight illum{};
        illum.axis={0,1,0};
        if(lights.suns){
            const auto& key=lights.entries[0].light;
            illum.axis=-key.direction;illum.flux=key.power*cfg.sunScale;
        }
        illum.sky=scene.sky*cfg.skyScale;
        illum.cone=frame.view.halfY/frame.view.rows;
        illum.occlusion=cfg.ao;illum.spread=cfg.spp>1?1.f:0.f;
        illum.tier=U(cfg.integrator);illum.shadows=cfg.shadows;
        auto query=[&](V origin,V dir,U mask,optics::OpticalHit& sample){
            Ray r{origin,dir};
            Hit h=bvh.closest(r,farClip,.0001f,mask);
            if(!h)return false;
            auto s=bvh.surface(r,h);
            const auto& draw=pose.draws[h.id];
            const auto& mesh=scene.meshes[draw.mesh];
            auto face=mesh.triangles[h.face];
            const auto& a=mesh.vertices[face.a];const auto& b=mesh.vertices[face.b];const auto& c=mesh.vertices[face.c];
            float u=a.u*(1-h.u-h.v)+b.u*h.u+c.u*h.v,v=a.v*(1-h.u-h.v)+b.v*h.u+c.v*h.v;
            if(pose.air.active())s.albedo=exterior::iceFinish(s.albedo,s.n,draw.inverse.point(s.p),
                s.p/pose.air.light.w,h.id,U(scene.materials[s.material].finish));
            bool back=dot(draw.inverse.transpose(cross(b.p-a.p,c.p-a.p)),dir)>0;
            sample={s.p,s.n,s.faceN,draw.inverse.point(s.p),s.albedo,s.emission,
                    s.roughness,s.metal,s.ior,s.transmission,u,v,h.t,U(scene.materials[s.material].finish),h.id,s.material,back};
            return true;
        };
        auto visible=[&](V origin,V dir,float limit){return !bvh.occluded({origin,dir},limit,.0001f,1u);};
        auto extra=[&](const optics::OpticalHit& h,V v,U key,U& count){
            U start=pose.water.active()?1u:0u;
            if(lights.entries.size()<=std::min(start,lights.suns))return V{};
            Surface s{h.point,h.n,h.face,h.base,h.emit,h.metal,h.rough,h.trans,h.ior,h.mat};
            Rng rng{key};
            V value{};
            for(U i=start;i<lights.suns;++i)value+=illuminant(s,v,lights.entries[i],1,rng,count,false);
            if(lights.suns<lights.entries.size())for(int j=0;j<cfg.localLights;++j){
                auto pick=lights.pick(s.p,rng.value());
                value+=illuminant(s,v,lights.entries[pick.index],pick.mass,rng,count,false)/float(cfg.localLights);
            }
            return value;
        };
        optics::OpticalHit hit{};U secondary=0;
        V c=optics::transport(pose.water,illum,ray.o,ray.d,seed,hit,rays,secondary,query,visible,extra);
        counters.secondary+=secondary;
        primaryHit=hit.id!=none;depth=primaryHit?hit.t:farClip;
        if(primaryHit&&representative){
            out.normal={hit.n,dot(hit.point-frame.view.eye,frame.view.forward)};
            out.albedo={hit.base,hit.rough};out.emission={hit.emit,hit.metal};
            V oldPoint=pose.draws[hit.id].previous.point(hit.local);
            out.motion={frame.previous.project(oldPoint),1};out.tag.x=hit.id+1;out.tag.y=hit.mat+1;
        }
        return valid(c)?maxv(c,V(0)):V(0);
    }
    V illuminant(const Surface& s,V v,const WeightedLight& l,float probability,Rng& rng,U& count,bool multi)const{
        const Light& light=l.light;
        bool sun=light.kind==LightKind::Sun,disk=light.kind==LightKind::Disk;
        V vector=sun?-light.direction:light.position-s.p;
        V energy=light.power;
        if((sun||disk)&&light.radius>0){
            float a=tau*rng.value();float radius=std::sqrt(rng.value())*light.radius;
            V x=tangent(light.direction),y=cross(light.direction,x);
            vector+=(x*std::cos(a)+y*std::sin(a))*radius;
        }
        float dist=std::max(length(vector),.00001f);V dir=vector/dist;
        float cosine=dot(dir,s.n);
        if(cosine<=0||dot(dir,s.faceN)<=0)return {};
        float pdf=1;
        if(sun)energy*=cfg.sunScale;
        else{
            float c=-dot(dir,light.direction);
            if(disk&&c<=.00001f)return {};
            pdf=dist*dist/std::max(.000001f,disk?c*pi*sq(light.radius):1.f);
            energy*=1/std::max(pdf,.00001f);
            if(light.kind==LightKind::Spot)energy*=smooth(light.outer,light.inner,c);
            if(peak(energy)<=0)return {};
        }
        if(cfg.shadows){
            ++count;float limit=sun?farClip:dist-std::max(.00025f,3*offsetSize(s.p));
            if(bvh.occluded({offsetOrigin(s.p,s.faceN,dir),dir},limit))return {};
        }
        Brdf brdf=evaluateBrdf(s.albedo,s.metal,s.roughness,s.n,v,dir);
        float mis=multi&&disk&&light.emitter!=none?powerHeuristic(pdf*probability*cfg.localLights,brdf.pdf):1;
        return brdf.value*energy*(cosine*mis/probability);
    }
    V radiance(Ray ray,Rng& rng,Feature& out,bool representative,U& rays,bool& primaryHit,RowCount& counters,float& depth)const{
        if(optical)return refractive(ray,rng.key,out,representative,rays,primaryHit,counters,depth);
        V sum{},weight(1);float prevPdf=0;
        float day=pose.air.active()?pose.air.weather.xyz.x:1;depth=farClip;
        bool lens=false;
        bool path=cfg.integrator==Integrator::Path;
        int depthLimit=cfg.integrator==Integrator::Direct?1:cfg.bounces;
        for(int b=0;b<depthLimit;++b){
            Hit hit=bvh.closest(ray);++rays;if(b)++counters.secondary;
            if(!hit){
                if(b==0)return V(stars(ray.d,scene.stars));
                sum+=weight*scene.sky*(cfg.skyScale*day*(.57f+.43f*ray.d.y));break;
            }
            Surface s=bvh.surface(ray,hit);V v=-ray.d;
            if(pose.air.active())s.albedo=exterior::iceFinish(s.albedo,s.n,pose.draws[hit.id].inverse.point(s.p),
                s.p/pose.air.light.w,hit.id,U(scene.materials[s.material].finish));
            if(b==0){
                primaryHit=true;depth=hit.t;
                lens=scene.materials[s.material].finish==Finish::Lens;
                if(representative){
                    out.normal={s.n,dot(s.p-frame.view.eye,frame.view.forward)};
                    out.albedo={s.albedo,s.roughness};out.emission={s.emission,s.metal};
                    auto& d=pose.draws[hit.id];V oldPoint=d.previous.point(d.inverse.point(s.p));
                    out.motion={frame.previous.project(oldPoint),1};out.tag.x=hit.id+1;out.tag.y=s.material+1;
                }
            }
            V emitted=b>0&&pose.air.active()?V(luma(s.emission)):s.emission;
            if(path&&b>0&&prevPdf>0&&peak(emitted)>0&&cfg.localLights>0){
                U index=lights.byObject[hit.id];
                if(index!=none&&lights.entries[index].light.kind==LightKind::Disk){
                    auto& e=lights.entries[index].light;
                    float c=dot(e.direction,v),mass=lights.pick(ray.o,0,index).mass;
                    emitted*=c<=0?0:powerHeuristic(prevPdf,mass*cfg.localLights*hit.t*hit.t/(c*pi*sq(e.radius)));
                }
            }
            sum+=weight*emitted;
            bool multi=path&&b+1<depthLimit;
            for(U i=0;i<lights.suns;++i)sum+=weight*illuminant(s,v,lights.entries[i],1,rng,rays,multi);
            if(lights.suns<lights.entries.size()){
                for(int i=0;i<cfg.localLights;++i){
                    auto light=lights.pick(s.p,rng.value());
                    sum+=weight*illuminant(s,v,lights.entries[light.index],light.mass,rng,rays,multi)/float(cfg.localLights);
                }
            }
            if(!path){
                float ambient=1;
                if(cfg.ao>0&&b==0){
                    V d=rng.hemi(s.n);++rays;
                    if(bvh.occluded({offsetOrigin(s.p,s.faceN,d),d},cfg.ao))ambient=.23f;
                }
                if(pose.air.active())ambient*=exterior::diffuseReturn(pose.air,s.n,s.p);
                sum+=weight*s.albedo*scene.sky*(cfg.skyScale*(ambient*day)*(1-.6f*s.metal)*(.8f+.2f*s.n.y));
            }
            if(b+1==depthLimit)break;
            V dir;float specProb=.2f+.7f*s.metal;
            if(!path&&(s.roughness>.64f||s.metal<.12f))break;
            if(!path||rng.value()<specProb){
                float a=std::max(.002f,s.roughness*s.roughness),u=rng.value(),phi=tau*rng.value();
                float cosT=std::sqrt((1-u)/std::max(1.e-7f,1+(a*a-1)*u));
                V x=tangent(s.n);V micro=s.n*cosT+(x*std::cos(phi)+cross(s.n,x)*std::sin(phi))*std::sqrt(std::max(0.f,1-cosT*cosT));
                dir=reflect(ray.d,micro);
            }else dir=rng.hemi(s.n);
            if(dot(dir,s.faceN)<=0||dot(dir,s.n)<=0)break;
            if(path){
                Brdf br=evaluateBrdf(s.albedo,s.metal,s.roughness,s.n,v,dir);
                if(br.pdf<1.e-8f)break;
                prevPdf=br.pdf;weight*=br.value*(dot(dir,s.n)/br.pdf);
                if(b>=2){
                    float chance=std::clamp(peak(weight),.08f,.94f);
                    if(rng.value()>=chance)break;
                    weight*=1/chance;
                }
            }else{
                V f0=mix(V(.04f),s.albedo,s.metal);
                float k=1-sat(dot(s.n,v));weight*=(f0+(V(1)-f0)*(sq(sq(k))*k))*(.73f*(1-s.roughness));
            }
            ray={offsetOrigin(s.p,s.faceN,dir),dir};
        }
        if(pose.air.active()&&!lens)sum=V(luma(sum));
        return valid(sum)?maxv(sum,V(0)):V(0);
    }
    Feature traceCell(int x,int y,RowCount& counters)const{
        Feature out;out.motion.w=1;
        float values[12]{};U rays=0,hitCount=0,total=0;float centerDist=1.e8f;V avg{};
        U cell=U(y*frame.view.cols+x);
        int n=cfg.samples;
        for(int k=0;k<n;++k){
            float mean=0,m2=0;int used=0;V result{};float cov=0;
            U base=hash32(cell*131u+U(k)*4327u+cfg.seed+(cfg.fixedNoise?0u:frame.number)*0x568fu);
            for(int j=0;j<cfg.spp;++j){
                Rng rng{hash32(base+U(j)*1103u)};
                float u=.5f,v=.5f;
                if(cfg.spp>1){
                    u=fract(uniform(base+81)+float(j)*.75487767f);v=fract(uniform(base+117)+float(j)*.5698403f);
                }
                V uv=stratification(n,k,u,v);
                float d=sq(uv.x-.5f)+sq(uv.y-.5f);
                bool hit=false;
                Ray ray=frame.view.ray(x+uv.x,y+uv.y);float depth;
                V c=radiance(ray,rng,out,d<centerDist,rays,hit,counters,depth);
                if(pose.air.active())c=exterior::atmosphere(pose.air,ray.o,ray.d,depth,c,
                    frame.view.halfY/frame.view.rows,cfg.skyScale,cfg.shadows?sat(pose.air.terrain.w*cfg.sunScale):0.f,
                    rays,[&](V p,V direction,float limit){return !bvh.occluded({p,direction},limit);});
                if(hit){centerDist=std::min(d,centerDist);++hitCount;cov+=1;}
                result+=c;++used;++total;
                if(cfg.stopError>0){
                    float l=luma(c),delta=l-mean;mean+=delta/used;m2+=delta*(l-mean);
                    if(used>=8&&m2<sq(cfg.stopError*(.02f+mean))*used*(used-1))break;
                }
            }
            avg+=result/float(used);values[k]=luma(result)/used;out.radiance.w+=cov/used;
        }
        out.radiance.xyz=avg/float(n);out.radiance.w/=n;
        counters.hits+=hitCount;out.tag.z=rays;out.tag.w=total;
        // Distant cloud layers reproject by view direction. They never
        // borrow a surface's motion or compete with its depth history.
        if(pose.air.active()&&!out.tag.x&&!frame.view.ortho&&!frame.previous.ortho){
            Ray sky=frame.view.ray(x+.5f,y+.5f);
            out.motion={frame.previous.project(frame.previous.eye+sky.d*1000.f),1};
        }
        expandPattern(out.pattern,values,n);return out;
    }
};
class CpuRenderer final:public Renderer {
    const Scene& scene;
    Jobs jobs;
    CpuAccel accel;
    LightTable lights;
    std::vector<Feature> history,scratch;
    Grid prev;
    std::vector<RowCount> counters;
    Output output;
    bool ready=false;
public:
    CpuRenderer(const Scene& w,int n):scene(w),jobs(n),accel(w,jobs){}
    std::string name()const override{return "CPU BVH / "+std::to_string(jobs.threads())+" threads";}
    void submit(const Pose& pose,const FrameInput& f,const Atlas& atlas)override{
        if(ready)throw std::runtime_error("CPU frame already pending");
        auto start=Clock::now();f.settings.validate();
        int w=f.view.cols,h=f.view.rows;
        Size cells=Size(w)*h;
        if(cells>scratch.capacity()||cells>history.capacity()||f.diagnostics)
            requireHostMemory(sizeof(Feature)*((cells>scratch.capacity()?cells:0)+
                (cells>history.capacity()?cells:0)+(f.diagnostics?cells:0)),"CPU frame");
        output={};output.grid.reset(w,h);auto& stats=output.stats;
        stats.frame=f.number;stats.measure(pose);
        accel.update(pose);lights.build(pose);stats.asMs=ms(start);stats.accelBytes=accel.bytes();stats.geometryBytes=scene.bytes();
        Tracer tracer{scene,pose,accel,f,f.settings,lights,scene.usesOptics()};scratch.resize(Size(w)*h);counters.assign(h,RowCount{});
        auto t=Clock::now();
        jobs.parallel(h,[&](int y){for(int x=0;x<w;++x)scratch[y*w+x]=tracer.traceCell(x,y,counters[y]);});
        stats.lightingMs=ms(t);t=Clock::now();
        computeHistory(f,scratch,history,jobs);
        stats.historyMs=ms(t);t=Clock::now();
        jobs.parallel(h,[&](int y){for(int x=0;x<w;++x)output.grid.cells[y*w+x]=mapCell(x,y,f,scratch,prev,atlas,pose.air.active(),pose.water.active());});
        stats.mappingMs=ms(t);
        for(auto& a:scratch){stats.rays+=a.tag.z;stats.primary+=a.tag.w;}
        for(auto& row:counters){stats.hits+=row.hits;stats.secondary+=row.secondary;}
        stats.paths=stats.primary;stats.queued=1;
        if(f.diagnostics)output.features=scratch;
        history.swap(scratch);prev=output.grid;ready=true;stats.latencyMs=ms(start);
    }
    Output take()override{if(!ready)throw std::runtime_error("No CPU frame");ready=false;return std::move(output);}
    int slots()const override{return 1;}
    int pending()const override{return int(ready);}
};
}
std::unique_ptr<Renderer> cpu(const Scene& s,int n){
    requireHostMemory(s.triangleCount()*152+s.objects.size()*448,"CPU acceleration");
    return std::make_unique<CpuRenderer>(s,n);
}
}
