#include "lighting.hpp"
namespace astra {
namespace {
F4 diagonal(V p){return {p.x+p.y+p.z,p.x-p.y-p.z,p.y-p.x-p.z,p.z-p.x-p.y};}
}
// A balanced spatial tree of finite emitters. Leaves stay in a contiguous
// range, allowing both next-event sampling and the matching BSDF-hit MIS
// density to traverse exactly the same conditional probabilities.
void LightTable::build(const Pose& p){
    entries.clear();nodes.clear();byObject.assign(p.draws.size(),none);
    for(auto& light:p.lights)if(light.kind==LightKind::Sun&&peak(light.power)>0)entries.push_back({light});
    suns=U(entries.size());if(suns>8)throw std::runtime_error("At most eight suns are supported");
    for(auto& light:p.lights){
        if(light.kind==LightKind::Sun||peak(light.power)<=0)continue;
        if(light.emitter!=none&&(light.emitter>=p.draws.size()||!p.draws[light.emitter].mask))continue;
        float flux=luma(light.power);
        if(light.kind==LightKind::Disk)flux*=pi*sq(light.radius);
        if(light.kind==LightKind::Spot)flux*=std::max(.04f,(1-light.outer)*.5f);
        entries.push_back({light,std::max(flux,1.e-10f)});
    }
    if(entries.size()==suns)return;
    auto buildNode=[&](auto& self,U first,U end)->U{
        U idx=U(nodes.size());nodes.emplace_back();
        if(first+1==end){
            const auto& entry=entries[first];
            auto& light=entry.light;
            if(light.emitter!=none)byObject[light.emitter]=first;
            nodes[idx]={light.position,V(light.kind==LightKind::Disk?light.radius:0.f),entry.flux,0,0,0,first};
            auto support=diagonal(light.position);
            float r=1.73205081f*nodes[idx].half.x;
            nodes[idx].slabLo={support.xyz-V(r),support.w-r};
            nodes[idx].slabHi={support.xyz+V(r),support.w+r};
            return idx;
        }
        Aabb bound;
        for(U i=first;i<end;++i)bound.expand(entries[i].light.position);
        V d=bound.size();int axis=d.x>d.y?0:1;if(d.z>d[axis])axis=2;
        U mid=first+(end-first)/2;
        std::nth_element(entries.begin()+first,entries.begin()+mid,entries.begin()+end,
            [axis](const WeightedLight& a,const WeightedLight& b){
                float x=a.light.position[axis],y=b.light.position[axis];
                return x==y?a.light.name<b.light.name:x<y;
            });
        U left=self(self,first,mid),right=self(self,mid,end);
        const auto& l=nodes[left];const auto& r=nodes[right];
        bound.expand(l.center+l.half);bound.expand(l.center-l.half);
        bound.expand(r.center+r.half);bound.expand(r.center-r.half);
        nodes[idx]={bound.center(),bound.size()*.5f,l.flux+r.flux,mid,left,right,none};
        nodes[idx].slabLo={minv(l.slabLo.xyz,r.slabLo.xyz),std::min(l.slabLo.w,r.slabLo.w)};
        nodes[idx].slabHi={maxv(l.slabHi.xyz,r.slabHi.xyz),std::max(l.slabHi.w,r.slabHi.w)};
        return idx;
    };
    buildNode(buildNode,suns,U(entries.size()));
}
float LightTable::branch(const LightNode& n,V p)const{
    auto diag=diagonal(p);
    auto potential=[&](const LightNode& child){
        V r=maxv(absV(child.center-p)-child.half,V(0));
        // Distance to the cluster rather than to its centroid prevents
        // small local fixtures losing all of their weight to the core.
        // At the equator of a circular rail, two branch boxes may meet
        // near the sensor even if the closest opposite light is far away.
        float gap=std::max(peak(maxv(child.slabLo.xyz-diag.xyz,diag.xyz-child.slabHi.xyz)),
            std::max(child.slabLo.w-diag.w,diag.w-child.slabHi.w));
        float d2=std::max(len2(r),sq(std::max(gap,0.f))/3);
        return child.flux/std::max(1.e-6f,d2+.00002f*len2(child.half));
    };
    float l=potential(nodes[n.left]),r=potential(nodes[n.right]);
    return std::clamp(l/std::max(l+r,1.e-30f),.001f,.999f);
}
LightSample LightTable::pick(V p,float u,U target)const{
    if(nodes.empty())return {none,0};
    U index=0;float mass=1;
    while(nodes[index].leaf==none){
        const auto& node=nodes[index];float q=branch(node,p);
        if(target==none?u<q:target<node.split){
            index=node.left;mass*=q;u/=q;
        }else{
            index=node.right;mass*=1-q;u=(u-q)/(1-q);
        }
    }
    return {nodes[index].leaf,std::max(mass,1.e-30f)};
}
static float distribution(float nh,float a2){
    float q=nh*nh*(a2-1)+1;return a2/(pi*std::max(q*q,1.e-14f));
}
Brdf evaluateBrdf(V base,float metal,float rough,V n,V v,V l){
    float nl=sat(dot(n,l)),nv=sat(dot(n,v));
    if(nl<1.e-6f||nv<1.e-6f)return {{},0};
    V h=unit(v+l,n);float nh=sat(dot(n,h)),vh=sat(dot(v,h));
    float alpha=std::max(.002f,rough*rough),a2=alpha*alpha;
    float D=distribution(nh,a2);
    float vis=.5f/std::max(1.e-7f,nl*std::sqrt(nv*nv*(1-a2)+a2)+nv*std::sqrt(nl*nl*(1-a2)+a2));
    V f0=mix(V(.04f),base,metal);
    float d=1-vh;V F=f0+(V(1)-f0)*(sq(sq(d))*d);
    float p=.2f+.7f*metal;
    return {(V(1)-F)*base*((1-metal)/pi)+F*(D*vis),mix(nl/pi,D*nh/std::max(4*vh,1.e-7f),p)};
}
float stars(V dir,float density){
    if(density<=0)return 0;
    // A deterministic direction field on six cube faces. Only primary misses use this.
    V a=absV(dir);int k=a.x>a.y?(a.x>a.z?0:2):(a.y>a.z?1:2);
    float x=dir[(k+1)%3]/a[k]*90+90,y=dir[(k+2)%3]/a[k]*90+90;
    U h=U(x)*419u+U(y)*7381u+U(k)*841097u+(dir[k]<0?127u:0u);
    if(uniform(h)>.11f*density)return 0;
    float d=sq(fract(x)-.5f)+sq(fract(y)-.5f);
    float level=uniform(h^0x7319u);
    return std::max(0.f,1-d*13.f)*(.03f+.46f*sq(sq(level)));
}
V stratification(int count,int i,float u,float v){
    int nx=count==12?3:count>=4?2:1;
    int ny=count/nx;return {(float(i%nx)+u)/nx,(float(i/nx)+v)/ny,0};
}
void expandPattern(std::array<float,12>& dst,const float* values,int n){
    int nx=n==12?3:n>=4?2:1,ny=n/nx;
    for(int k=0;k<12;++k){
        float x=std::clamp((k%3+.5f)*nx/3-.5f,0.f,float(nx-1));
        float y=std::clamp((k/3+.5f)*ny/4-.5f,0.f,float(ny-1));
        int l=int(x),t=int(y),r=std::min(l+1,nx-1),b=std::min(t+1,ny-1);
        dst[k]=mix(mix(values[t*nx+l],values[t*nx+r],x-l),mix(values[b*nx+l],values[b*nx+r],x-l),y-t);
    }
}
}
