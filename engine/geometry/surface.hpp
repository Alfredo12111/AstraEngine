#pragma once
#include "builder.hpp"

namespace astra::geometry {
// Uniform Catmull-Rom interpolation of a control net. Endpoint replication
// avoids requiring callers to maintain artificial ghost control points.
template<class T> T spline(std::span<const T> points,float u){
    if(points.empty())throw std::runtime_error("Empty section curve");
    int last=int(points.size())-1;
    float t=sat(u)*last;
    int i=int(t);t-=i;
    T a=points[std::max(0,i-1)],b=points[i],c=points[std::min(i+1,last)],d=points[std::min(i+2,last)];
    return b+((c-a)+((a*2.f-b*5.f+c*4.f-d)+((b-c)*3.f+d-a)*t)*t)*(.5f*t);
}
// Shared indexing and smooth, area-weighted normals on doubly curved sheets.
// u wraps for lathed solids and garments. A seam has a single normal. An
// optional material function makes surface strips independently addressable.
template<class Position, class MaterialAt>
Mesh patch(std::string name,int nu,int nv,bool wrap,Position position,MaterialAt material){
    if(nu<1||nv<1||(wrap&&nu<3)||nu>8192||nv>8192||Size(nu+1)*(nv+1)>5000000)
        throw std::runtime_error("Invalid surface resolution");
    Mesh m;m.name=std::move(name);
    int width=nu+int(!wrap);
    m.vertices.resize(Size(width)*(nv+1));m.triangles.reserve(Size(nu)*nv*2);
    for(int j=0;j<=nv;++j)for(int i=0;i<width;++i){
        float u=float(i)/nu,v=float(j)/nv;
        m.vertices[Size(j)*width+i]={position(u,v),u,{},v,{}};
    }
    auto tri=[&](U i,U j,U k,U mat){
        auto& a=m.vertices[i];auto& b=m.vertices[j];auto& c=m.vertices[k];
        V n=cross(b.p-a.p,c.p-a.p);
        if(len2(n)<1.e-17f)return;
        a.n+=n;b.n+=n;c.n+=n;m.triangles.push_back({i,j,k,mat});
    };
    for(int j=0;j<nv;++j)for(int i=0;i<nu;++i){
        U p=j*width+i,q=j*width+(i+1)%width;
        U id=material((i+.5f)/nu,(j+.5f)/nv);
        if((i+j)%2){tri(p,q,p+width,id);tri(q,q+width,p+width,id);}
        else{tri(p,q,q+width,id);tri(p,q+width,p+width,id);}
    }
    for(auto& v:m.vertices){
        v.n=unit(v.n);v.t={tangent(v.n),1};
    }
    return m;
}
template<class Position>
void sheet(Builder& b,int u,int v,bool wrap,U mat,Position fn,M tr={}){
    b.append(patch("Loft",u,v,wrap,fn,[mat](float,float){return mat;}),tr);
}
// Section centres in physical coordinates. Radii are along the two transverse
// axes of a rotation-minimising frame, suitable for limbs, branches and hulls.
struct Section {V p;float a,b;};
inline Section operator+(Section x,Section y){return {x.p+y.p,x.a+y.a,x.b+y.b};}
inline Section operator-(Section x,Section y){return {x.p-y.p,x.a-y.a,x.b-y.b};}
inline Section operator*(Section x,float u){return {x.p*u,x.a*u,x.b*u};}
template<class Sculpt>
void sections(Builder& b,V guide,std::span<const Section> keys,U mat,int sides,int rings,Sculpt deformation){
    if(keys.size()<2||rings<1||rings>4096)throw std::runtime_error("Invalid section count");
    std::vector<M> frames;
    for(int i=0;i<=rings;++i){
        float t=float(i)/rings;
        Section s=spline(keys,t);
        V axis=unit(spline(keys,t+.002f).p-spline(keys,t-.002f).p);
        guide=unit(guide-axis*dot(axis,guide),tangent(axis));
        frames.push_back({guide*std::max(.0001f,s.a),cross(axis,guide)*std::max(.0001f,s.b),axis,s.p});
    }
    sheet(b,sides,rings,true,mat,[&](float u,float v){
        const M& frame=frames[std::clamp(int(v*rings+.5f),0,rings)];
        return frame.point(deformation(u*tau,v,polar(u*tau)));
    });
}
inline void loft(Builder& b,V guide,std::initializer_list<Section> keys,U mat,int sides=16,int rings=20){
    sections(b,guide,{keys.begin(),keys.size()},mat,sides,rings,[](float,float,V p){return p;});
}
}
