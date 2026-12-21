#include "mineral.hpp"

namespace astra::geo {
namespace {
struct Plane {
    V n;
    float d;
    float side(V p)const{return dot(n,p)-d;}
};
using Cut=std::vector<Plane>;
using Polygon=std::vector<V>;

// Each exposed crystal face is the intersection of the growth plane with
// the other half spaces. New terminal and spall planes really remove mass.
Polygon slice(Plane face,const Cut& planes){
    V n=unit(face.n),x=tangent(n)*6,y=cross(n,x),c=face.n*(face.d/len2(face.n));
    Polygon poly{c-x-y,c+x-y,c+x+y,c-x+y},next;
    next.reserve(14);
    for(auto plane:planes){
        if(len2(face.n-plane.n)<1.e-12f&&std::abs(face.d-plane.d)<1.e-7f)continue;
        next.clear();
        V a=poly.back();float first=plane.side(a);
        for(V b:poly){
            float last=plane.side(b);
            if((first>0)!=(last>0)){
                V p=mix(a,b,first/(first-last));
                if(next.empty()||len2(next.back()-p)>1.e-12f)next.push_back(p);
            }
            if(last<=0&&(next.empty()||len2(next.back()-b)>1.e-12f))next.push_back(b);
            a=b;first=last;
        }
        if(next.size()>2&&len2(next.front()-next.back())<1.e-12f)next.pop_back();
        poly.swap(next);
        if(poly.size()<3)return {};
    }
    return poly;
}
void facet(Mesh& out,const Polygon& p,V normal,U mat,bool inset,float marker){
    if(p.size()<3)return;
    V centre{};
    for(V v:p)centre+=v;
    centre=centre/float(p.size());
    V n=unit(normal);
    U base=U(out.vertices.size());
    int count=int(p.size());
    for(V v:p)out.vertices.push_back({v,inset?0.f:1.f,n,marker});
    if(inset){
        for(V v:p)out.vertices.push_back({mix(v,centre,.066f),1.f,n,marker});
        for(int i=0;i<count;++i){
            U a=base+i,b=base+(i+1)%count;
            out.triangles.push_back({a,b,b+count,mat});
            out.triangles.push_back({a,b+count,a+count,mat});
        }
        base+=count;
    }
    for(int i=1;i<count-1;++i)out.triangles.push_back({base,base+i,base+i+1,mat});
}
}
Mesh Mineral::grow(std::string label,int detail)const{
    Mesh out;out.name=std::move(label);
    Rng rng{seed};
    bool blade=habit==Habit::Blade,spar=habit==Habit::Spar;
    bool splinter=habit==Habit::Splinter;
    int sides=blade||spar?4:6;
    float skew=blade?.24f:spar?.37f:.0f;
    float taper=splinter?.23f:.074f*rng.value();
    Cut hull{{{0,0,-1},0}};
    std::vector<V> normals;
    for(int i=0;i<sides;++i){
        float t=tau*i/sides+.048f*(rng.value()-.5f);
        V n{std::cos(t),std::sin(t)+skew*std::cos(t),taper*(.74f+.48f*rng.value())};
        normals.push_back(n);
        hull.push_back({n,.83f+.197f*rng.value()});
    }
    // Monoclinic tablets terminate on opposing sloping cleavage planes.
    // Quartz has unequal rhombohedral faces and a displaced apex.
    if(blade||spar){
        float slope=(spar?.154f:.065f)+.039f*rng.value();
        hull.push_back({{slope,-.029f,1},.939f});
        hull.push_back({{-.117f,.018f,1},1.008f});
        hull.push_back({{.061f,.142f,1},1.022f});
        hull.push_back({{.03f,-.103f,1},1.014f});
    }else{
        float rise=(splinter?.215f:.146f)+rng.value()*.081f;
        float dx=.48f*(rng.value()-.5f),dy=.43f*(rng.value()-.5f);
        for(int i=0;i<sides;++i){
            float h=rise*(i%2?.78f:1.09f);
            V n=normals[i]*h;n.z=1;
            hull.push_back({n,1+dx*n.x+dy*n.y-.028f*rng.value()});
        }
    }
    if(detail>=1){
        for(int i=0;i<sides;++i){
            auto a=hull[i+1],b=hull[(i+1)%sides+1];
            hull.push_back({a.n+b.n,a.d+b.d-.017f-rng.value()*.051f});
        }
        if(detail==2){
            // Spall a few exposed corners. The support point is computed
            // on the existing crystal, so no chip can float above it.
            for(int i=0;i<4;++i){
                float a=rng.value()*tau;
                V n{.21f*std::cos(a),.21f*std::sin(a),.38f+rng.value()};
                float support=-20;
                for(auto plane:hull)for(V p:slice(plane,hull))support=std::max(support,dot(n,p));
                hull.push_back({n,support-.007f-.026f*rng.value()});
            }
        }
    }
    for(U i=0;i<U(hull.size());++i){
        auto face=hull[i];
        facet(out,slice(face,hull),face.n,surface,detail>0,i>U(sides)?1.f:0.f);
    }
    // Partial internal cleavage fans and enclosed growth phantoms. The
    // ragged edges stop short of the outside faces, preventing z fighting.
    if(detail>0){
        int sheets=detail==1?2:5+int(3*rng.value());
        for(int i=0;i<sheets;++i){
            float a=rng.value()*tau,tilt=.036f+.3f*rng.value();
            V n{tilt*std::cos(a),tilt*std::sin(a),1.f};
            float h=.14f+.74f*rng.value();
            auto p=slice({n,h},hull);
            if(p.size()<3)continue;
            V centre{};for(V v:p)centre+=v;
            centre=centre/float(p.size());
            V anchor=mix(centre,p[i%p.size()],.55f);
            float spread=.14f+.84f*rng.value();
            Polygon broken;
            for(Size k=0;k<p.size();++k){
                V v=p[k],m=mix(v,p[(k+1)%p.size()],.45f);
                broken.push_back(mix(anchor,v,spread*(.71f+.28f*rng.value())));
                broken.push_back(mix(anchor,m,spread*(.33f+.58f*rng.value())));
            }
            for(Size k=0;k<broken.size();++k){
                V b=broken[k],c=broken[(k+1)%broken.size()];
                facet(out,{anchor,b,c},n,fracture,false,.22f+.63f*rng.value());
            }
        }
    }
    return out;
}
}
