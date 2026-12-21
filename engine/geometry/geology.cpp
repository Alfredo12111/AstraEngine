#include "geology.hpp"
#include "engine/core/jobs.hpp"

namespace astra::geo {
float noise(V p,U seed){
    V q{std::floor(p.x),std::floor(p.y),std::floor(p.z)};
    V f=p-q;f=f*f*(V(3)-f*2);
    constexpr U x=0x70ac97d1u,y=0x76af3c55u,z=0x1b9b6b55u;
    U k=U(I(q.x))*x+U(I(q.y))*y+U(I(q.z))*z+seed;
    auto row=[&](U a){return mix(uniform(a),uniform(a+x),f.x);};
    return 2*mix(mix(row(k),row(k+y),f.y),mix(row(k+z),row(k+y+z),f.y),f.z)-1;
}
float strata(V p){
    return p.y+.066f*p.x-.092f*p.z+11*noise(p*.006f)+1.7f*noise(p*.041f);
}
float relief(V p,U seed){
    float v=noise(p,seed),a=.54f;
    for(int i=0;i<4;++i){
        p=V{p.y+p.z*.3f,p.z-p.x*.1f,p.x-p.y*.23f}*2.03f+V{8,3,-5};
        v+=a*noise(p,seed);a*=.51f;
    }
    return v;
}
U Sheet::point(V p,float u,float v){
    mesh.vertices.push_back({p,u,{},v,{}});
    return U(mesh.vertices.size()-1);
}
void Sheet::face(U a,U b,U c,U m){
    auto& v=mesh.vertices;
    V n=cross(v[b].p-v[a].p,v[c].p-v[a].p);
    if(len2(n)<1.e-17f)return;
    mesh.triangles.push_back({a,b,c,m});
    n=unit(n);
    v[a].n+=n;v[b].n+=n;v[c].n+=n;
}
void Sheet::quad(U a,U b,U c,U d,U m){
    const auto& v=mesh.vertices;
    if(len2(v[a].p-v[c].p)<len2(v[b].p-v[d].p)){
        face(a,b,c,m);face(a,c,d,m);
    }else{
        face(a,b,d,m);face(b,c,d,m);
    }
}
void Sheet::rows(U start,int columns,int spans,U material,bool wrap){
    for(int j=0;j<spans;++j){
        U first=start+j*columns;
        for(int i=0;i<columns-int(!wrap);++i){
            U a=first+i,b=first+(i+1)%columns;
            quad(a,b,b+columns,a+columns,material);
        }
    }
}
Mesh Sheet::take(){
    for(auto& v:mesh.vertices)v.n=unit(v.n);
    return std::move(mesh);
}

// Surface nets. One vertex per straddling cell, joined around sign-changing
// lattice edges. Only two slabs of samples and indices are ever resident.
Mesh contour(std::string name,U material,Aabb box,float cell,const Field& field,const Warp& warp,std::stop_token stop){
    V count=box.size()/cell;
    if(!valid(count)||cell<=0||peak(count)>1024||-peak(-count)<2||count.x*count.y*count.z>64000000)
        throw std::runtime_error("Invalid contour sampling budget");
    int nx=int(std::ceil(count.x))+1,ny=int(std::ceil(count.y))+1,nz=int(std::ceil(count.z))+1;
    int plane=nx*ny;
    std::vector<float> density(2*plane);
    std::vector<U> indices(2*plane,none);
    // A field is pure and expensive, especially away from the surface.
    // Keep both slabs bounded and parallelize rows only. Vertex numbering,
    // diagonal choice and normal accumulation remain in traversal order.
    Jobs jobs(plane<4096?1:0);
    Sheet out(std::move(name));
    for(int z=0;z<nz;++z){
        if(stop.stop_requested())throw std::runtime_error("Contour generation cancelled");
        int current=(z&1)*plane,back=plane-current;
        jobs.parallel(ny,[&](int y){
            for(int x=0;x<nx;++x)
                density[current+x+nx*y]=field(box.lo+V{float(x),float(y),float(z)}*cell);
        });
        if(!z)continue;
        for(int y=1;y<ny;++y)for(int x=1;x<nx;++x){
            int xy=x+nx*y,i=current+xy,k=back+xy;
            const float s[]={density[k-nx-1],density[k-nx],density[k-1],density[k],
                             density[i-nx-1],density[i-nx],density[i-1],density[i]};
            unsigned mask=0;
            for(int j=0;j<8;++j)if(s[j]>0)mask|=1u<<j;
            indices[i]=none;
            if(mask==0||mask==255)continue;
            V centre{};float total=0;
            for(int j=0;j<7;++j)for(int axis=0;axis<3;++axis){
                int d=1<<axis;
                if((j&d)||((s[j]>0)==(s[j+d]>0)))continue;
                V corner{float(j&1),float((j>>1)&1),float(j>>2)};
                corner[axis]=s[j]/(s[j]-s[j+d]);
                centre+=corner;total+=1;
            }
            V p=box.lo+(V{float(x-1),float(y-1),float(z-1)}+centre/total)*cell;
            U a=indices[i]=out.point(warp?warp(p):p);
            auto connect=[&](int edge,int b,int c,int d){
                if((s[0]>0)==(s[edge]>0))return;
                if(indices[b]==none||indices[c]==none||indices[d]==none)return;
                if(s[0]>0)std::swap(b,d);
                out.quad(a,indices[b],indices[c],indices[d],material);
            };
            if(y>1&&z>1)connect(1,i-nx,k-nx,k);
            if(x>1&&z>1)connect(2,k,k-1,i-1);
            if(x>1&&y>1)connect(4,i-1,i-nx-1,i-nx);
        }
    }
    return out.take();
}

int HeightQuery::x(float v)const{return std::clamp(int(sat((v-low.x)/extent.x)*size),0,size-1);}
int HeightQuery::z(float v)const{return std::clamp(int(sat((v-low.z)/extent.z)*size),0,size-1);}
HeightQuery::HeightQuery(const Mesh& mesh,M tr){
    std::vector<V> points;
    points.reserve(mesh.vertices.size());
    V hi(-1.e30f);low=V(1.e30f);
    for(auto& v:mesh.vertices){
        V p=tr.point(v.p);
        low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        points.push_back(p);
    }
    extent=hi-low+V(.00001f);
    patches.reserve(mesh.triangles.size());
    for(auto t:mesh.triangles){
        V a=points[t.a],b=points[t.b],c=points[t.c];
        V u=b-a,v=c-a;
        float det=u.x*v.z-v.x*u.z;
        if(std::abs(det)<1.e-10f)continue;
        int left=x(std::min({a.x,b.x,c.x})),right=x(std::max({a.x,b.x,c.x}));
        int start=z(std::min({a.z,b.z,c.z})),end=z(std::max({a.z,b.z,c.z}));
        U id=U(patches.size());
        patches.push_back({a,u,v,1.f/det});
        for(int j=start;j<=end;++j)for(int i=left;i<=right;++i)bins[j*size+i].push_back(id);
    }
}
bool HeightQuery::project(V& p,bool bottom)const{
    bool found=false;
    for(U id:bins[z(p.z)*size+x(p.x)]){
        const auto& a=patches[id];V d=p-a.origin;
        float u=(d.x*a.v.z-a.v.x*d.z)*a.det;
        float v=(d.z*a.u.x-a.u.z*d.x)*a.det;
        if(u<-.00001f||v<-.00001f||u+v>1.00001f)continue;
        float height=a.origin.y+u*a.u.y+v*a.v.y;
        if(!found||(bottom?height<p.y:height>p.y))p.y=height;
        found=true;
    }
    return found;
}
Mesh escarpment(std::string name,U mat,std::span<const Section> knots,int sides,int intervals,U seed,float erosion,float fluting){
    if(knots.size()<2||sides<3||intervals<1)throw std::runtime_error("Invalid rock profile");
    Sheet out(std::move(name));
    float shift=uniform(seed+63)*tau,angle=uniform(seed+970)*tau;
    for(int j=0;j<=intervals;++j){
        float f=float(j)*(knots.size()-1)/intervals;
        int k=std::min(int(f),int(knots.size())-2);
        auto a=knots[k],b=knots[k+1];
        float y=mix(a.height,b.height,f-k),radius=mix(a.radius,b.radius,f-k);
        V drift{mix(a.shiftX,b.shiftX,f-k),y,mix(a.shiftZ,b.shiftZ,f-k)};
        for(int i=0;i<sides;++i){
            float t=i*tau/sides;V n{std::cos(t),0,-std::sin(t)};
            float bend=dot(n,V{.27f,.0f,-.34f});
            float h=y+erosion*(.08f*bend+.024f*noise(n*2+V{0,y*3,0},seed));
            float joint=noise(n*3.8f+V{0,h*2,0},seed);
            float weather=relief(n*4+V{0,h*11,0},seed+226);
            float bed=noise({h*24,angle,bend*.67f},seed+10);
            float stripe=std::abs(std::sin(h*71+shift+joint*.48f));
            float gash=1-smooth(.01f,.26f,std::abs(noise(n*6+V{0,h,0},seed+316)));
            float flute=.5f+.5f*std::cos(t*17+angle+.65f*joint+1.1f*std::sin(4*t+shift));
            float fold=std::pow(flute,2.4f)*(.55f+.45f*bed);
            float gain=1+erosion*(.18f*std::sin(3*t+shift)+.11f*std::cos(7*t+angle)+.16f*joint+
                .14f*bed+.091f*weather-.066f*(1-stripe)-.12f*gash)+fluting*(fold-.2f);
            V p=drift+n*(radius*std::max(.15f,gain));
            p.y+=erosion*std::min(1.f,radius*2)*(.018f*weather+.043f*bend+.013f*joint);
            out.point(p,t,h);
        }
    }
    out.rows(0,sides,intervals,mat,true);
    for(int cap=0;cap<2;++cap){
        auto k=cap?knots.back():knots.front();
        U base=cap?intervals*sides:0,centre=out.point({k.shiftX,k.height,k.shiftZ});
        for(int i=0;i<sides;++i){
            U a=base+i,b=base+(i+1)%sides;
            if(!cap)std::swap(a,b);
            out.face(a,b,centre,mat);
        }
    }
    return out.take();
}
Mesh breccia(std::string name,U mat,U seed,int sides,int rows){
    Sheet out(std::move(name));
    auto round=[](float v){return std::copysign(std::pow(std::abs(v),.65f),v);};
    for(int j=0;j<=rows;++j){
        float l=(float(j)/rows-.5f)*pi;
        for(int i=0;i<sides;++i){
            float a=tau*i/sides;
            V v{std::cos(l)*std::cos(a),std::sin(l),-std::cos(l)*std::sin(a)};
            if(j==0||j==rows)v={0,j?1.f:-1.f,0};
            V p{round(v.x),round(v.y),round(v.z)};
            float joint=dot(p,{.8f,-.61f,.72f});
            p*=1+.26f*noise(v*2,seed)+.12f*noise(v*4,seed+119)-.18f*smooth(.55f,.8f,joint);
            p.y+=.108f*p.z;
            out.point(p);
        }
    }
    out.rows(0,sides,rows,mat,true);
    return out.take();
}
}
