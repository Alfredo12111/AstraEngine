#include "bvh.hpp"
#include <numeric>
#if !defined(ASTRA_SCALAR_BVH) && (defined(__SSE2__) || defined(_M_X64))
#define ASTRA_BVH_SSE 1
#include <bit>
#include <emmintrin.h>
#endif
namespace astra {
#if defined(ASTRA_BVH_SSE)
void Bvh::Packet::update(const std::vector<BvhNode>& tree){
    for(int lane=0;lane<4;++lane){
        if(source[lane]==none)break;
        const auto& b=tree[source[lane]].box;
        for(int k=0;k<3;++k){bounds[k][0][lane]=b.lo[k];bounds[k][1][lane]=b.hi[k];}
    }
}
U Bvh::pack(U index){
    if(nodes[index].count)return index|leafBit;
    U result=U(wide.size());wide.emplace_back();
    int used=0;
    for(U a:{nodes[index].first,nodes[index].first+1}){
        auto add=[&](U id){
            U child=pack(id);
            wide[result].source[used]=id;wide[result].next[used]=child;++used;
        };
        if(nodes[a].count)add(a);
        else{add(nodes[a].first);add(nodes[a].first+1);}
    }
    wide[result].update(nodes);return result;
}
#endif
void Bvh::build(const std::vector<Aabb>& bounds,int leaf){
    if(bounds.empty())throw std::runtime_error("Cannot build empty BVH");
    order.resize(bounds.size());std::iota(order.begin(),order.end(),0u);
    nodes.clear();nodes.reserve(bounds.size()+1);nodes.emplace_back();
    divide(bounds,0,0,U(order.size()),0,leaf);
#if defined(ASTRA_BVH_SSE)
    wide.clear();wide.reserve(nodes.size()/3+1);pack(0);
#endif
}
void Bvh::divide(const std::vector<Aabb>& boxes,U index,U first,U count,int depth,int leaf){
    Aabb bounds,centers;
    for(U i=first;i<first+count;++i){auto& box=boxes[order[i]];bounds.expand(box);centers.expand(box.center());}
    nodes[index]={bounds,first,count};
    if(count<=U(leaf)||depth>=46)return;
    constexpr int bins=12;
    int axis=-1,cut=0;
    float best=bounds.area()*float(count);
    auto bucket=[&](int d,U id){
        float f=(boxes[id].center()[d]-centers.lo[d])/centers.size()[d];
        return std::clamp(int(f*bins),0,bins-1);
    };
    for(int d=0;d<3;++d){
        if(centers.size()[d]<1.e-7f)continue;
        struct Bin {Aabb b;U size=0;} hist[bins];
        for(U i=first;i<first+count;++i){
            U id=order[i];auto& bin=hist[bucket(d,id)];bin.b.expand(boxes[id]);++bin.size;
        }
        float right[bins];Aabb r;U nr=0;
        for(int i=bins-1;i>0;--i){r.expand(hist[i].b);nr+=hist[i].size;right[i]=r.area()*nr;}
        Aabb l;U nl=0;
        for(int i=0;i<bins-1;++i){
            l.expand(hist[i].b);nl+=hist[i].size;if(nl==0||nl==count)continue;
            float cost=l.area()*nl+right[i+1]+.65f*bounds.area();
            if(cost<best){best=cost;axis=d;cut=i;}
        }
    }
    U middle=0;
    if(axis>=0)middle=U(std::partition(order.begin()+first,order.begin()+first+count,
        [&](U id){return bucket(axis,id)<=cut;})-order.begin())-first;
    if(!middle||middle==count){
        if(count<12)return;
        middle=count/2;V e=centers.size();int d=e.x>e.y?(e.x>e.z?0:2):(e.y>e.z?1:2);
        std::nth_element(order.begin()+first,order.begin()+first+middle,order.begin()+first+count,
          [&](U a,U b){return boxes[a].center()[d]<boxes[b].center()[d];});
    }
    U left=U(nodes.size());nodes[index].first=left;nodes[index].count=0;
    nodes.resize(left+2);
    divide(boxes,left,first,middle,depth+1,leaf);
    divide(boxes,left+1,first+middle,count-middle,depth+1,leaf);
}
void Bvh::refit(const std::vector<Draw>& draws){
    for(Size i=nodes.size();i--;){
        auto& node=nodes[i];Aabb b;
        if(node.count){for(U j=0;j<node.count;++j)b.expand(draws[order[node.first+j]].bounds);}
        else{b=nodes[node.first].box;b.expand(nodes[node.first+1].box);}
        node.box=b;
    }
#if defined(ASTRA_BVH_SSE)
    for(auto& pkt:wide)pkt.update(nodes);
#endif
}
template<class Visitor>bool Bvh::visit(Ray ray,float& limit,Visitor&& test)const{
    auto inv=[](float v){return std::abs(v)<1e-20f?std::copysign(1e20f,v):1.f/v;};
    V reciprocal{inv(ray.d.x),inv(ray.d.y),inv(ray.d.z)};
    auto nearT=[&](const Aabb& box){
        V a=(box.lo-ray.o)*reciprocal,b=(box.hi-ray.o)*reciprocal;
        V l=minv(a,b),h=maxv(a,b);
        float t=std::max(0.f,peak(l)),exit=-peak(-h);
        return t<=exit*(1.f+5.e-7f)?t:farClip;
    };
#if defined(ASTRA_BVH_SSE)
    if(nearT(nodes.front().box)>=limit)return false;
    if(nodes.front().count){
        for(U id:order)if(test(id))return true;
        return false;
    }
    const __m128 ox=_mm_set1_ps(ray.o.x),oy=_mm_set1_ps(ray.o.y),oz=_mm_set1_ps(ray.o.z);
    const __m128 dx=_mm_set1_ps(reciprocal.x),dy=_mm_set1_ps(reciprocal.y),dz=_mm_set1_ps(reciprocal.z);
    int sx=reciprocal.x<0,sy=reciprocal.y<0,sz=reciprocal.z<0;
    struct Entry{U node;float near;};
    // Depth is at most 23 packets, with at most three deferred siblings.
    Entry stack[72];int sp=1;stack[0]={0,0};
    while(sp){
        Entry e=stack[--sp];if(e.near>=limit)continue;
        if(e.node&leafBit){
            const auto& leaf=nodes[e.node^leafBit];
            for(U i=leaf.first;i<leaf.first+leaf.count;++i)if(test(order[i]))return true;
            continue;
        }
        const auto& node=wide[e.node];
        auto interval=[](const float* plane,__m128 origin,__m128 scaleValue){
            return _mm_mul_ps(_mm_sub_ps(_mm_load_ps(plane),origin),scaleValue);
        };
        auto& p=node.bounds;
        auto lowX=interval(p[0][sx],ox,dx),highX=interval(p[0][1-sx],ox,dx);
        auto lowY=interval(p[1][sy],oy,dy),highY=interval(p[1][1-sy],oy,dy);
        auto lowZ=interval(p[2][sz],oz,dz),highZ=interval(p[2][1-sz],oz,dz);
        auto d=_mm_max_ps(_mm_max_ps(lowX,lowY),_mm_max_ps(lowZ,_mm_setzero_ps()));
        auto t=_mm_mul_ps(_mm_min_ps(_mm_min_ps(highX,highY),highZ),_mm_set1_ps(1.f+5.e-7f));
        U mask=U(_mm_movemask_ps(_mm_and_ps(_mm_cmple_ps(d,t),_mm_cmplt_ps(d,_mm_set1_ps(limit)))));
        if(!mask)continue;
        alignas(16) float distance[4];_mm_store_ps(distance,d);
        int base=sp;
        while(mask){
            int i=std::countr_zero(mask);mask&=mask-1;
            if(node.source[i]==none)continue;
            float a=distance[i];int at=sp++;
            while(at>base&&stack[at-1].near<a){stack[at]=stack[at-1];--at;}
            stack[at]={node.next[i],a};
        }
    }
    return false;
#else
    struct Entry{U node;float near;};
    Entry stack[50];int sp=1;stack[0]={0,nearT(nodes[0].box)};
    while(sp){
        auto e=stack[--sp];if(e.near>=limit)continue;
        const auto& node=nodes[e.node];
        if(node.count){for(U i=node.first;i<node.first+node.count;++i)if(test(order[i]))return true;}
        else{
            U a=node.first,b=a+1;float ta=nearT(nodes[a].box),tb=nearT(nodes[b].box);
            if(ta<tb){std::swap(ta,tb);std::swap(a,b);}
            if(ta<limit)stack[sp++]={a,ta};
            if(tb<limit)stack[sp++]={b,tb};
        }
    }
    return false;
#endif
}
CpuAccel::CpuAccel(const Scene& s,Jobs& jobs):scene(s),bottom(s.meshes.size()),faces(s.meshes.size()){
    jobs.parallel(int(bottom.size()),[&](int i){
        const auto& mesh=s.meshes[i];std::vector<Aabb> bounds(mesh.triangles.size());
        faces[i].resize(bounds.size());
        for(Size j=0;j<bounds.size();++j){
            auto& b=bounds[j];const auto& t=mesh.triangles[j];
            V a=mesh.vertices[t.a].p,c=mesh.vertices[t.b].p,d=mesh.vertices[t.c].p;
            b.expand(a);b.expand(c);b.expand(d);faces[i][j]={a,c-a,d-a};
        }
        bottom[i].build(bounds);
    });
}
void CpuAccel::update(const Pose& p){
    if(!pose||age>=96||resident!=p.resident){
        resident=p.resident;
        // Keep one masked leaf for a completely hidden scene.
        std::vector<Aabb> boxes;boxes.reserve(resident.size());
        for(U id:resident)boxes.push_back(p.draws[id].bounds);
        if(boxes.empty())boxes.push_back(p.draws.at(0).bounds);
        top.build(boxes,2);
        if(!resident.empty())top.remap(resident);
        age=0;
    }else top.refit(p.draws);
    pose=&p;++age;
}
template<bool any>bool CpuAccel::trace(Ray ray,Hit& hit,float minT,U mask)const{
    return top.visit(ray,hit.t,[&](U id){
        const Draw& d=pose->draws[id];if(!(mask&d.mask))return false;
        Ray local{d.inverse.point(ray.o),d.inverse.vec(ray.d)};
        const auto& meshFaces=faces[d.mesh];
        return bottom[d.mesh].visit(local,hit.t,[&](U face){
            const auto& t=meshFaces[face];V a=t.origin,b=t.u,c=t.v;
            V p=cross(local.d,c),s=local.o-a;float det=dot(b,p);if(std::abs(det)<1.e-11f)return false;
            float inv=1/det,u=dot(s,p)*inv;if(u<0||u>1)return false;
            V q=cross(s,b);float v=dot(local.d,q)*inv;if(v<0||u+v>1)return false;
            float dist=dot(c,q)*inv;if(dist<=minT||dist>=hit.t)return false;
            hit={dist,id,face,u,v};return any;
        });
    });
}
Hit CpuAccel::closest(Ray ray,float limit,float minT,U mask)const{Hit h;h.t=std::min(limit,farClip);trace<false>(ray,h,minT,mask);return h;}
bool CpuAccel::occluded(Ray ray,float limit,float minT,U mask)const{Hit h;h.t=std::min(limit,farClip);return trace<true>(ray,h,minT,mask);}
Surface CpuAccel::surface(Ray r,const Hit& h)const{
    const auto& d=pose->draws[h.id];const Mesh& mesh=scene.meshes[d.mesh];
    Triangle t=mesh.triangles[h.face];const auto& a=mesh.vertices[t.a];const auto& b=mesh.vertices[t.b];const auto& c=mesh.vertices[t.c];
    U mat=d.material==none?t.material:d.material;const auto& m=scene.materials[mat];
    V n=unit(d.inverse.transpose(a.n*(1-h.u-h.v)+b.n*h.u+c.n*h.v));
    V fn=unit(d.inverse.transpose(cross(b.p-a.p,c.p-a.p)),n);
    if(dot(fn,r.d)>0)fn=-fn;
    if(dot(fn,n)<0)n=-n;
    if(dot(n,r.d)>0)n=fn;
    float tint=d.tint*(1+m.variation*(uniform(h.id+scene.seed)-.5f));
    return {r.o+r.d*h.t,n,fn,minv(V(1),m.albedo*tint),m.emission*d.tint,m.metal,m.roughness,m.transmission,m.ior,mat};
}
template<class Visitor>void Bvh::overlap(Aabb region,Visitor&& test)const{
    U stack[50]{};int sp=1;
    while(sp){
        auto& node=nodes[stack[--sp]];
        if(peak(node.box.lo-region.hi)>0||peak(region.lo-node.box.hi)>0)continue;
        if(node.count)for(U k=0;k<node.count;++k)test(order[node.first+k]);
        else{stack[sp++]=node.first;stack[sp++]=node.first+1;}
    }
}
static float distance2(V point,V a,V b,V c){
    auto segment=[&](V p,V v){
        V e=point-p;
        return len2(e-v*sat(dot(v,e)/std::max(len2(v),1.e-18f)));
    };
    V ab=b-a,bc=c-b,ca=a-c,n=cross(ab,c-a);
    if(len2(n)>1.e-16f&&dot(cross(ab,point-a),n)>=0&&dot(cross(bc,point-b),n)>=0&&dot(cross(ca,point-c),n)>=0)
        return sq(dot(n,point-a))/len2(n);
    return std::min({segment(a,ab),segment(b,bc),segment(c,ca)});
}
Hit CpuAccel::proximity(V point,float limit,U mask)const{
    Hit nearHit;nearHit.t=limit;
    if(!pose||limit<=0)return nearHit;
    Aabb world{point-V(limit),point+V(limit)};
    top.overlap(world,[&](U id){
        auto& d=pose->draws[id];if(!(mask&d.mask))return;
        auto& mesh=scene.meshes[d.mesh];
        bottom[d.mesh].overlap(world.transformed(d.inverse),[&](U face){
            auto& f=mesh.triangles[face];
            auto p=[&](U i){return d.world.point(mesh.vertices[i].p);};
            float dist=distance2(point,p(f.a),p(f.b),p(f.c));
            if(dist<sq(nearHit.t))nearHit={std::sqrt(dist),id,face};
        });
    });
    return nearHit;
}
Size CpuAccel::bytes()const{Size b=top.bytes();for(auto& v:bottom)b+=v.bytes();for(auto& group:faces)b+=group.size()*sizeof(FaceData);return b;}
}
