#include "world.hpp"
#include <numeric>
#include <atomic>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace astra {
void Mesh::finalize(){
    bounds={};
    if(vertices.empty()||triangles.empty())throw std::runtime_error("Empty mesh: "+name);
    for(auto& v:vertices){
        if(!valid(v.p)||!valid(v.n)||!valid(v.t.xyz)||!std::isfinite(v.t.w)||!std::isfinite(v.u)||!std::isfinite(v.v)||
           peak(absV(v.p))>1.e6f||len2(v.n)<1.e-12f)throw std::runtime_error("Bad vertex: "+name);
        v.n=unit(v.n);if(len2(v.t.xyz)<1.e-12f)v.t={tangent(v.n),1};
        bounds.expand(v.p);
    }
    for(auto& t:triangles)if(std::max({t.a,t.b,t.c})>=vertices.size())throw std::runtime_error("Triangle index out of bounds: "+name);
}
U Scene::asset(Mesh m){
    m.finalize();
    // Asset identity is exact here. Normals, UVs, tangent handedness and
    // per-face material assignments participate. A fast fingerprint only
    // selects candidates, followed by a byte comparison of both arrays.
    auto fingerprint=[](const auto& items,std::uint64_t h){
        auto* p=reinterpret_cast<const unsigned char*>(items.data());
        Size n=items.size()*sizeof(items[0]);
        for(Size j=0;j<n;j+=8){
            std::uint64_t word;std::memcpy(&word,p+j,8);h=(h^word)*1099511628211ull;
        }
        return h;
    };
    static_assert(sizeof(Vertex)%8==0&&sizeof(Triangle)%8==0);
    auto key=fingerprint(m.vertices,fingerprint(m.triangles,14695981039346656037ull));
    auto same=[](const auto& a,const auto& b){
        return a.size()==b.size()&&std::memcmp(a.data(),b.data(),a.size()*sizeof(a[0]))==0;
    };
    auto& candidates=interned[key];
    for(U i:candidates)if(i<meshes.size()&&same(m.vertices,meshes[i].vertices)&&same(m.triangles,meshes[i].triangles))return i;
    Size required=m.vertices.size()*sizeof(Vertex)+m.triangles.size()*sizeof(Triangle);
    if(meshes.size()>=4096||required+assetBytes>(768ull<<20))throw std::runtime_error("Scene geometry budget exceeded");
    candidates.push_back(U(meshes.size()));assetBytes+=required;
    meshes.emplace_back(std::move(m));return U(meshes.size()-1);
}
U Scene::surface(Material m){
    if(!valid(m.albedo)||!valid(m.emission)||!std::isfinite(m.roughness)||!std::isfinite(m.metal))throw std::runtime_error("Invalid material: "+m.name);
    m.roughness=std::clamp(m.roughness,.025f,1.f);m.metal=sat(m.metal);
    m.albedo=minv(maxv(m.albedo,V(0)),V(1));m.emission=maxv(m.emission,V(0));
    materials.emplace_back(std::move(m));return U(materials.size()-1);
}
U Scene::group(std::string label,U parent,M local,Motion anim){
    if(parent>=groups.size()||groups.size()>=65536)throw std::runtime_error("Invalid group: "+label);
    groups.push_back({std::move(label),parent,local,anim});return U(groups.size()-1);
}
U Scene::place(U mesh,M local,U parent,U material,std::string label){
    if(mesh>=meshes.size()||parent>=groups.size()||objects.size()>=250000)throw std::runtime_error("Invalid instance: "+label);
    if(label.empty())label=meshes[mesh].name;
    objects.push_back({std::move(label),parent,mesh,material,local});return U(objects.size()-1);
}
std::uint64_t Scene::triangleCount()const{
    std::uint64_t n=0;for(auto& m:meshes)n+=m.triangles.size();return n;
}
std::uint64_t Scene::bytes()const{
    std::uint64_t n=0;
    for(auto& m:meshes)n+=m.triangles.size()*sizeof(Triangle)+m.vertices.size()*sizeof(Vertex);
    return n;
}
const Path& Scene::path(const std::string& id)const{
    for(const auto& p:paths)if(id.empty()||p.id==id)return p;
    throw std::runtime_error("No camera path named '"+id+"' in "+name);
}
void Scene::assignIds(){
    // IDs are namespaced under the parent and ordinal within a role.
    // Adding a component elsewhere in the hierarchy cannot renumber these.
    std::unordered_map<std::string,U> next;
    std::unordered_set<std::string> known;
    auto assign=[&](std::string& id,std::string prefix,const std::string& title){
        if(id.empty()){
            prefix+=title;
            U index=next[prefix]++;
            id=prefix+(index?"#"+std::to_string(index+1):"");
        }
        if(id.empty()||id.size()>4096||!known.insert(id).second)throw std::runtime_error("Duplicate or invalid identifier: "+id);
    };
    for(U i=0;i<groups.size();++i){
        auto& g=groups[i];
        if(i&&g.parent>=i)throw std::runtime_error("Group order violation");
        assign(g.id,i?groups[g.parent].id+"/":"",g.name);
    }
    for(auto& o:objects)assign(o.id,groups.at(o.group).id+"@",o.name);
}
bool Scene::usesOptics()const{
    return hydrology.enabled||std::any_of(materials.begin(),materials.end(),[](const Material& m){return m.transmission>0;});
}
void Scene::validate()const{
    if(meshes.empty()||objects.empty()||materials.empty()||paths.empty()||groups.empty())throw std::runtime_error("Scene needs geometry, material and camera");
    if(objects.size()>250000||meshes.size()>4096||lights.size()>16384||bytes()>(768ull<<20))throw std::runtime_error("Scene exceeds engine safety limit");
    auto in=[](float v,float low,float high){return std::isfinite(v)&&v>=low&&v<=high;};
    auto positive=[](V p,float high){return valid(p)&&-peak(-p)>=0&&peak(p)<=high;};
    climate.validate();
    hydrology.validate();waterways.validate();
    if(climate.enabled&&hydrology.enabled)throw std::runtime_error("Choose a single participating medium");
    if(!valid(terrain)||terrain.x<0||terrain.y<0||terrain.z<0||
       (terrain.x>0&&(!(terrain.y>.001f)||!(terrain.z>.001f)))||!valid(stack.xyz)||!in(stack.w,0,100))
        throw std::runtime_error("Invalid terrain or thermal source");
    for(U g:trails)if(g!=none&&g>=groups.size())throw std::runtime_error("Invalid atmospheric emitter");
    if(!in(metres,.001f,1000)||!positive(sky,100)||!in(stars,0,3)||!in(speed,0,20))throw std::runtime_error("Invalid environment");
    for(auto& m:materials)if(!positive(m.albedo,1)||!positive(m.emission,1.e6f)||!in(m.roughness,.025f,1)||
        !in(m.metal,0,1)||!in(m.variation,0,1)||!in(m.transmission,0,1)||!in(m.ior,1,10)||U(m.finish)>U(Finish::Runoff))
        throw std::runtime_error("Invalid surface: "+m.name);
    for(auto& mesh:meshes){
        if(mesh.vertices.empty()||mesh.triangles.empty()||!valid(mesh.bounds.lo)||!valid(mesh.bounds.hi)||
           peak(mesh.bounds.lo-mesh.bounds.hi)>0)throw std::runtime_error("Invalid bounds: "+mesh.name);
        for(auto& v:mesh.vertices)if(!valid(v.p)||!valid(v.n)||!valid(v.t.xyz)||!in(len2(v.n),.995f,1.005f)||
           !std::isfinite(v.u)||!std::isfinite(v.v)||!std::isfinite(v.t.w)||peak(v.p-mesh.bounds.hi)>0||peak(mesh.bounds.lo-v.p)>0)
            throw std::runtime_error("Invalid vertex or bounds in "+mesh.name);
        for(auto t:mesh.triangles)if(t.material>=materials.size()||std::max({t.a,t.b,t.c})>=mesh.vertices.size())
            throw std::runtime_error("Bad index or material in "+mesh.name);
    }
    auto check=[](M x){
        if(!valid(x.o)||!valid(x.x)||!valid(x.y)||!valid(x.z)||!valid(x.inverse().o)||peak(absV(x.o))>1.e6f)
            throw std::runtime_error("Invalid transform");
    };
    for(U i=0;i<groups.size();++i){
        if(i&&groups[i].parent>=i)throw std::runtime_error("Cyclic transform graph");
        check(groups[i].local);
        auto& motion=groups[i].motion;
        if(U(motion.driver)>U(Driver::Rotor)||!valid(motion.axis)||!valid(motion.travel)||!std::isfinite(motion.radiansPerSecond)||!std::isfinite(motion.duration)||motion.duration<=0||
           !std::isfinite(motion.offset)||!std::isfinite(motion.sway)||!std::isfinite(motion.cycles)||!std::isfinite(motion.loopSwing))
            throw std::runtime_error("Invalid animation for "+groups[i].name);
        float last=-1;
        for(auto& key:motion.track){
            if(!std::isfinite(key.phase)||key.phase<=last||key.phase<0||key.phase>=1||!valid(key.translation)||!valid(key.rotation)||!valid(key.scaling)||
               -peak(-key.scaling)<.0001f)throw std::runtime_error("Invalid keyframes for "+groups[i].name);
            last=key.phase;
        }
    }
    for(auto& o:objects){
        if(!in(o.pulse,0,1)||!in(o.pulseOffset,-100,100)||o.pulseCycles>60||!in(o.tint,0,16)||!in(o.minFootprint,0,1.e6f)||o.mask>255||o.group>=groups.size()||o.mesh>=meshes.size()||(o.medium!=none&&o.medium>=meshes.size())||
          (o.coarse!=none&&o.coarse>=meshes.size())||(o.material!=none&&o.material>=materials.size()))
            throw std::runtime_error("Bad reference: "+o.name);
        check(o.local);
    }
    std::unordered_set<U> emitters;
    for(auto& l:lights){
        if(U(l.kind)>3||l.parent>=groups.size()||!positive(l.power,1.e9f)||!valid(l.position)||!valid(l.direction)||
           (l.kind!=LightKind::Point&&len2(l.direction)<1.e-10f)||!in(l.radius,0,1.e5f)||
           (l.kind==LightKind::Spot&&(!in(l.outer,-1,1)||!in(l.inner,-1,1)||l.inner<=l.outer))||
           (l.kind==LightKind::Disk&&l.radius<=0)||
           (l.emitter!=none&&(l.emitter>=objects.size()||!emitters.insert(l.emitter).second||l.kind!=LightKind::Disk)))
            throw std::runtime_error("Invalid light: "+l.name);
    }
    std::unordered_set<std::string> names;
    for(auto& p:paths){
        if(p.keys.empty()||p.id.empty()||!names.insert(p.id).second||!std::isfinite(p.seconds)||p.seconds<=0)
            throw std::runtime_error("Invalid tour: "+p.id);
        for(auto& c:p.keys){
            if(c.inspection!=p.keys.front().inspection||
               (c.inspection!=none&&(c.inspection>=groups.size()||groups[c.inspection].motion.driver!=Driver::Transit)))
                throw std::runtime_error("Invalid moving camera frame on "+p.id);
            (void)View(c,80,25,2);
        }
    }
}
M Motion::at(double time,float loop,float angularGain)const{
    M keyed;
    if(!track.empty()){
        float phase=loop>=0?fract(loop):float(time/duration-std::floor(time/duration));
        auto next=std::upper_bound(track.begin(),track.end(),phase,[](float t,auto& k){return t<k.phase;});
        auto& left=next==track.begin()?track.back():*(next-1);
        auto& right=next==track.end()?track.front():*next;
        float from=left.phase-(next==track.begin()?1:0);
        float to=right.phase+(next==track.end()?1:0);
        float u=smooth(from,to,phase);
        V r=mix(left.rotation,right.rotation,u)*angularGain;
        keyed=move(mix(left.translation,right.translation,u))*rz(r.z)*ry(r.y)*rx(r.x)*scale(mix(left.scaling,right.scaling,u));
    }
    if(radiansPerSecond==0&&loopSwing==0&&sway==0&&len2(travel)==0&&loopTurns==0)return keyed;
    float f=loop>=0?fract(loop):float(std::remainder(time*cycles/60.,1.));
    float a=loop>=0?tau*loopTurns*f+loopSwing*std::sin(tau*f):float(std::remainder(time*radiansPerSecond,6.283185307179586));
    // A nonzero sub-cycle rate still makes one whole return trip in
    // periodic mode. Preserve phase at t=0 for the nonperiodic first frame.
    float whole=cycles==0?0:std::copysign(std::max(1.f,std::round(std::abs(cycles))),cycles);
    float v=std::sin(tau*(f*(loop>=0?whole:1.f)+offset));
    float travelPhase=loop<0?v:mix(std::sin(tau*offset),v,sat(std::abs(cycles)*.55f));
    return keyed*move(travel*travelPhase)*rotate(axis,a+sway*v);
}
void Pose::evaluate(const Scene& s,const View& cam,double time,float phase,bool reset,float bias,bool full,float period,bool retainLayout){
    if(!std::isfinite(time)||!std::isfinite(phase)||!std::isfinite(bias))throw std::runtime_error("Invalid animation time or LOD");
    if(s.speed==0)phase=-1;
    bool fresh=draws.size()!=s.objects.size();reset|=fresh;
    groups.resize(s.groups.size());draws.resize(s.objects.size());visible.resize(s.groups.size());
    auto& weather=s.climate;
    auto clock=time*s.speed;
    if(phase>=0&&(weather.enabled||s.hydrology.enabled)){
        if(!std::isfinite(period)||period<=0)throw std::runtime_error("Invalid weather period");
        period=std::clamp(period*s.speed,.001f,86400.f);
    }
    air=Air::sample(weather,clock,phase,period,s.metres);
    water=WaterFrame::sample(s.hydrology,s.waterways,clock,phase,period,s.metres);
    air.terrain={s.terrain};
    air.stack=s.stack;
    auto pass=Passage::sample(weather,clock,phase,period);
    for(U i=0;i<groups.size();++i){
        auto& g=s.groups[i];auto& motion=g.motion;
        visible[i]=!i||visible[g.parent];
        M movement;
        switch(motion.driver){
        case Driver::Tracking:
            if(weather.tracking){
                float cycles=std::max(1.f,std::round(period/motion.duration));
                float gain=phase<0?1.f:std::min(1.f,period/(cycles*96.f));
                movement=motion.at(clock,phase<0?phase:phase*cycles,gain);
            }
            break;
        case Driver::Transit:
            // A mounted inspection is independent of the live traffic
            // toggle. Disabling occasional flyovers must not hide its subject.
            if(cam.inspection==i)break;
            visible[i]=visible[i]&&pass.visible;
            movement=move(motion.travel*pass.seconds);break;
        case Driver::Rotor:
            if(cam.inspection!=none){
                double revolutions=motion.radiansPerSecond*.046/tau;
                float turns=phase>=0?fract(phase)*std::round(float(revolutions)*period):
                    float(std::remainder(clock*revolutions,1.));
                movement=rotate(motion.axis,turns*tau);
            }else movement=motion.at(pass.seconds,-1);
            break;
        case Driver::Gust:
            if(weather.vegetation&&weather.wind>0){
                float k=std::min(2.5f,weather.wind);
                float u=phase>=0?fract(phase)*std::round(motion.cycles*period/60.f):float(std::remainder(clock*motion.cycles/60.,1.));
                float bend=k*std::sin(tau*(u+motion.offset));
                movement=move(motion.travel*bend)*rotate(motion.axis,motion.sway*bend);
            }
            break;
        default:movement=motion.at(clock,phase);break;
        }
        M base=g.local*movement;
        groups[i]=i?groups[g.parent]*base:base;
    }
    if(air.active()&&(weather.traffic||cam.inspection!=none))for(U k=0;k<s.trails.size();++k){
        U group=s.trails[k];
        if(group==none||!visible[group])continue;
        const M& world=groups[group];
        V centre=world.o/s.metres;
        float gap=std::abs(centre.y-weather.cloudBase);
        float mass=(1.f-smooth(18.f,86.f,gap))*sat(.33f+.9f*weather.snow);
        if(mass<=0.f)continue;
        air.travel={unit(world.z),1.f};
        air.trail[k]={centre,mass};
    }
    represented=0;levels={};topologyChanged=fresh;
    resident.clear();resident.reserve(draws.size());entered=evicted=0;
    reused=0;
    if(!retainLayout)pages.clear();
    else if(reset||!retained){
        // A span cannot contain a light whose position in the sampling
        // hierarchy may change, or an instance with an independent pulse.
        pages.clear();
        std::vector<unsigned char> emitter(s.objects.size());
        for(const auto& l:s.lights)if(l.emitter!=none)emitter.at(l.emitter)=1;
        for(U i=0;i<draws.size();){
            U end=i;
            while(end<draws.size()&&s.objects[end].group==s.objects[i].group&&
                  !emitter[end]&&!s.objects[end].obstruction&&!s.objects[end].pulse)++end;
            if(end-i>=32){
                auto& p=pages.emplace_back();
                p.first=i;p.end=end;
            }
            i=std::max(i+1,end);
        }
    }
    bool sameLens=retained&&!reset&&lastFull==full&&(full||
        (bias==lastBias&&std::memcmp(&cam,&lastView,sizeof(View))==0));
    retained=retainLayout;lastView=cam;lastBias=bias;lastFull=full;
    auto update=[&](U i){
        const auto& obj=s.objects[i];auto& d=draws[i];
        M m=groups[obj.group]*obj.local;
        d.previous=reset?m:d.world;d.world=m;d.inverse=m.inverse();d.tint=obj.tint;d.material=obj.material;
        if(obj.obstruction){
            float u=phase>=0?fract(phase)*std::max(1.f,std::round(obj.pulseCycles*period/60.f)):
                float(std::remainder(clock*obj.pulseCycles/60.,1.));
            float flash=smooth(.08f,.24f,std::abs(fract(u+obj.pulseOffset)-.5f));
            d.tint*=weather.beacons?(1-obj.pulse*flash):0.f;
        }else if(obj.pulse>0){
            double f=phase>=0?fract(phase):std::remainder(time*s.speed/60.,1.);
            float wave=.5f+.5f*std::cos(tau*(float(f)*obj.pulseCycles+obj.pulseOffset));
            d.tint*=1-obj.pulse*(1-wave);
        }
        U id=obj.mesh,level=0,mask=visible[obj.group]?obj.mask:0;
        d.bounds=s.meshes[id].bounds.transformed(m);
        bool inspectBlade=cam.inspection!=none&&s.groups[obj.group].motion.driver==Driver::Rotor;
        if(!full&&!inspectBlade&&(obj.coarse!=none||obj.medium!=none||obj.minFootprint>0)){
            V center=d.bounds.center(),screen=cam.project(center);
            float r=.5f*length(d.bounds.size());
            float meters=cam.ortho>0?1.f:std::max(length(center-cam.eye)-r,.05f);
            float footprint=bias*r*cam.rows/(cam.halfY*meters);
            float margin=footprint*1.8f;
            // Keep off-camera proxies available to shadows and reflections.
            if(screen.z<-r||screen.x<-margin||screen.x>cam.cols+margin||screen.y<-margin||screen.y>cam.rows+margin)
                footprint*=.42f;
            auto threshold=[&](U l){return reset?1.f:d.level<l?.86f:1.14f;};
            if(footprint<obj.minFootprint*threshold(3)){level=3;mask=0;}
            else if(obj.coarse!=none&&footprint<12*threshold(2)){id=obj.coarse;level=2;}
            else if(obj.medium!=none&&footprint<40*threshold(1)){id=obj.medium;level=1;}
            if(id!=obj.mesh)d.bounds=s.meshes[id].bounds.transformed(m);
        }
        if(mask){
            resident.push_back(i);
            entered+=fresh||!d.mask||d.mesh!=id;
        }
        if(!fresh&&d.mask&&(!mask||d.mesh!=id))++evicted;
        topologyChanged|=id!=d.mesh||mask!=d.mask;d.mesh=id;d.level=level;d.mask=mask;
        ++levels[level];if(mask)represented+=s.meshes[id].triangles.size();
    };
    U next=0;
    for(auto& p:pages){
        while(next<p.first)update(next++);
        U g=s.objects[p.first].group;
        p.start=U(resident.size());
        bool fixed=p.revision&&std::memcmp(&groups[g],&p.basis,sizeof(M))==0;
        if(sameLens&&fixed&&p.settled&&p.shown==bool(visible[g])){
            // Preserve the exact LOD decision and its hysteresis. No work is
            // required for the transforms, inverse, bounds or previous pose.
            resident.insert(resident.end(),p.active.begin(),p.active.end());
            for(U i=0;i<4;++i)levels[i]+=p.levels[i];
            represented+=p.represented;
            reused+=p.end-p.first;next=p.end;
            continue;
        }
        auto base=levels;auto count=represented;
        while(next<p.end)update(next++);
        for(U i=0;i<4;++i)p.levels[i]=levels[i]-base[i];
        p.represented=represented-count;
        p.active.assign(resident.begin()+p.start,resident.end());
        p.basis=groups[g];p.shown=visible[g]!=0;p.settled=reset||fixed;
        // The stamp is unique across independent pose streams and resizes.
        static std::atomic<std::uint64_t> stamp{1};
        p.revision=stamp.fetch_add(1,std::memory_order_relaxed);
    }
    while(next<draws.size())update(next++);
    lights=s.lights;bool firstSun=true;
    for(auto& l:lights){
        M g=groups[l.parent];l.position=g.point(l.position);l.direction=unit(g.vec(l.direction));
        if(air.active()){
            l.power*=weather.daylight;
            if(firstSun&&l.kind==LightKind::Sun){
                air.light.xyz=-l.direction;air.terrain.w=sat(peak(l.power)*.36f);firstSun=false;
            }
        }
        if(l.emitter!=none)l.power*=draws.at(l.emitter).tint;
    }
}
static Camera curve(const Path& path,double t){
    auto& keys=path.keys;int n=int(keys.size());if(n==1)return keys.front();
    auto get=[&](int i)->const Camera&{return keys[path.closed?(i+n)%n:std::clamp(i,0,n-1)];};
    double step=std::clamp(t,0.,1.)*(path.closed?n:n-1);
    int i=int(step);float u=float(step-i);
    auto cubic=[&](auto field){
        auto a=get(i-1).*field,b=get(i).*field,c=get(i+1).*field,d=get(i+2).*field;
        return b+((c-a)+((a*2-b*5+c*4-d)+(-a+b*3-c*3+d)*u)*u)*(.5f*u);
    };
    Camera cam{cubic(&Camera::eye),cubic(&Camera::target),unit(cubic(&Camera::up)),
        std::clamp(cubic(&Camera::fov),2.f,165.f),std::max(0.f,cubic(&Camera::ortho)),keys.front().inspection};
    return cam;
}
void Path::prepare(){
    if(keys.empty())throw std::runtime_error("Camera has no keys: "+id);
    arc.assign(257,0);V p=keys[0].eye;
    for(int i=1;i<=256;++i){V q=curve(*this,i/256.).eye;arc[i]=arc[i-1]+length(q-p);p=q;}
    if(arc.back()<.001f)arc.clear();
    else for(float& v:arc)v/=arc.back();
}
Camera Path::sample(double phase)const{
    if(keys.empty()||!std::isfinite(phase))throw std::runtime_error("Invalid camera track");
    double t=closed?phase-std::floor(phase):std::clamp(phase,0.,1.);
    if(!arc.empty()){
        auto j=std::clamp(int(std::upper_bound(arc.begin(),arc.end(),float(t))-arc.begin()),1,int(arc.size())-1);
        t=(j-1+(t-arc[j-1])/std::max(1.e-8f,arc[j]-arc[j-1]))/(arc.size()-1);
    }
    return curve(*this,t);
}
}
