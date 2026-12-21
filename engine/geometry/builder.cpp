#include "builder.hpp"
namespace astra {
U Builder::vertex(V p,V n,float u,float v){
    if(mesh.vertices.size()>6000000)throw std::runtime_error("Mesh too large: "+mesh.name);
    mesh.vertices.push_back({p,u,n,v,{tangent(n),1}});return U(mesh.vertices.size()-1);
}
void Builder::face(U a,U b,U c,U m){mesh.triangles.push_back({a,b,c,m});}
void Builder::append(const Mesh& src,M transform,U overrideMat){
    U first=U(mesh.vertices.size());auto inv=transform.inverse();
    for(Vertex v:src.vertices){
        v.p=transform.point(v.p);v.n=unit(inv.transpose(v.n));v.t.xyz=unit(transform.vec(v.t.xyz));
        mesh.vertices.push_back(v);
    }
    for(auto t:src.triangles)face(first+t.a,first+t.b,first+t.c,overrideMat==none?t.material:overrideMat);
}
void Builder::tri(V a,V b,V c,U mat){
    V n=cross(b-a,c-a);if(len2(n)<1.e-16f)return;
    n=unit(n);U i=vertex(a,n);vertex(b,n,1,0);vertex(c,n,1,1);face(i,i+1,i+2,mat);
}
void Builder::quad(V a,V b,V c,V d,U mat){
    V n=cross(b-a,d-a);if(len2(n)<1.e-16f){tri(a,b,c,mat);tri(a,c,d,mat);return;}
    n=unit(n);U i=vertex(a,n);vertex(b,n,1,0);vertex(c,n,1,1);vertex(d,n,0,1);
    face(i,i+1,i+2,mat);face(i,i+2,i+3,mat);
}
void Builder::box(V p,V size,U m,M orient){
    V x=orient.x*(size.x*.5f),y=orient.y*(size.y*.5f),z=orient.z*(size.z*.5f);
    auto sides=[&](V n,V a,V b){
        V c=p+n;
        quad(c-a-b,c+a-b,c+a+b,c-a+b,m);c=p-n;
        quad(c-a-b,c-a+b,c+a+b,c+a-b,m);
    };
    sides(x,y,z);sides(y,z,x);sides(z,x,y);
}
void Builder::beam(V a,V b,float width,float depth,U mat,V up){
    V axis=b-a;float L=length(axis);if(L<1e-6f)return;
    V x=axis/L,y=unit(cross(up,x),tangent(x));
    box((a+b)*.5f,{L,width,depth},mat,{x,y,cross(x,y),{}});
}
void Builder::cone(V a,V b,float r0,float r1,U m,int n,bool caps){
    if(n<3||n>1024||r0<0||r1<0||r0+r1<=0)throw std::runtime_error("Invalid frustum");
    float height=length(b-a);if(height<1.e-6f)return;
    M t=basisZ(b-a);U i0=U(mesh.vertices.size());
    for(int j=0;j<n;++j){
        V r=t.vec(polar(tau*j/n));V norm=unit(r*height+t.z*(r0-r1));
        vertex(a+r*r0,norm,float(j)/n,0);vertex(b+r*r1,norm,float(j)/n,1);
    }
    for(int j=0;j<n;++j){
        U l=i0+2*j,r=i0+2*((j+1)%n);if(r0>0)face(l,r,r+1,m);if(r1>0)face(l,r+1,l+1,m);
    }
    if(caps)for(int top=0;top<2;++top){
        float radius=top?r1:r0;if(radius<=0)continue;
        U start=U(mesh.vertices.size());
        for(int j=0;j<n;++j){V v=polar(tau*j/n);vertex((top?b:a)+t.vec(v)*radius,top?t.z:-t.z,.5f+v.x*.5f,.5f+v.y*.5f);}
        for(int j=1;j<n-1;++j)face(start,start+j+(top?0:1),start+j+top,m);
    }
}
void Builder::ball(V p,float r,U m,int n,int h){
    if(n<3||h<2||n>1024||h>512||r<=0)throw std::runtime_error("Invalid sphere");
    U i0=U(mesh.vertices.size());
    for(int k=0;k<=h;++k)for(int j=0;j<n;++j){
        float b=pi*(float(k)/h-.5f);V v=polar(tau*j/n,(k==0||k==h)?0:std::cos(b),std::sin(b));
        vertex(p+v*r,v,float(j)/n,float(k)/h);
        if(k<h){U a=i0+k*n+j,b1=i0+k*n+(j+1)%n;if(k)face(a,b1,b1+n,m);if(k+1<h)face(a,b1+n,a+n,m);}
    }
}
void Builder::arc(float inner,float outer,float z0,float z1,float begin,float end,U mat,int n,M t,bool caps){
    if(n<1||n>65536||inner<0||inner>=outer||z1<=z0||end<=begin)throw std::runtime_error("Invalid annulus: "+mesh.name);
    auto section=[&](float a){return std::array<V,4>{
        t.point(polar(a,inner,z0)),t.point(polar(a,outer,z0)),t.point(polar(a,outer,z1)),t.point(polar(a,inner,z1))};};
    auto first=section(begin),prev=first;
    bool closed=std::abs(end-begin-tau)<1.e-5f;
    for(int i=1;i<=n;++i){
        auto next=(i==n&&closed)?first:section(mix(begin,end,float(i)/n));
        for(int j=0;j<4;++j){
            int k=(j+1)&3;
            if(inner==0&&j==3)continue;
            if(inner==0&&j==0)tri(prev[0],next[1],prev[1],mat);
            else if(inner==0&&j==2)tri(prev[2],next[2],prev[3],mat);
            else quad(prev[j],next[j],next[k],prev[k],mat);
        }
        prev=next;
    }
    if(caps&&!closed){quad(first[0],first[1],first[2],first[3],mat);quad(prev[0],prev[3],prev[2],prev[1],mat);}
}
void Builder::torus(float R,float r,U m,int n,int sides,M t,float start,float end){
    if(n<2||n>65536||sides<3||sides>512||r<=0||r>=R)throw std::runtime_error("Invalid torus");
    U first=U(mesh.vertices.size());bool loop=std::abs(end-start-tau)<1.e-5f;
    for(int i=0;i<n+(loop?0:1);++i){
        V dir=polar(mix(start,end,float(i)/n));
        for(int j=0;j<sides;++j){
            float b=tau*j/sides;V norm=dir*std::cos(b)+V{0,0,std::sin(b)};
            vertex(t.point(dir*R+norm*r),unit(t.vec(norm)),float(i)/n,float(j)/sides);
        }
    }
    for(int i=0;i<n;++i)for(int j=0;j<sides;++j){
        int next=loop?(i+1)%n:i+1;
        U a=first+i*sides+j,b=first+next*sides+j,c=first+next*sides+(j+1)%sides,d=first+i*sides+(j+1)%sides;
        face(a,b,c,m);face(a,c,d,m);
    }
}
void Builder::sweep(std::span<const V> path,float r,U m,int sides,bool caps){
    if(path.size()<2||r<=0||sides<3||sides>512)throw std::runtime_error("Invalid sweep");
    U first=U(mesh.vertices.size());V axis=tangent(unit(path[1]-path[0]));
    for(Size i=0;i<path.size();++i){
        V n=unit(path[std::min(i+1,path.size()-1)]-path[i==0?0:i-1]);
        axis=unit(axis-n*dot(n,axis),tangent(n));V b=cross(n,axis);
        for(int j=0;j<sides;++j){
            float a=tau*j/sides;V v=axis*std::cos(a)+b*std::sin(a);
            vertex(path[i]+v*r,v,float(j)/sides,float(i)/(path.size()-1));
        }
        if(i)for(int j=0;j<sides;++j){
            U a=first+U(i-1)*sides+j,d=first+U(i-1)*sides+(j+1)%sides;
            face(a,d,d+sides,m);face(a,d+sides,a+sides,m);
        }
    }
    if(caps)for(int j=1;j<sides-1;++j){
        U last=first+U(path.size()-1)*sides;
        tri(mesh.vertices[first].p,mesh.vertices[first+j+1].p,mesh.vertices[first+j].p,m);
        tri(mesh.vertices[last].p,mesh.vertices[last+j].p,mesh.vertices[last+j+1].p,m);
    }
}
void Builder::hex(V center,float radius,float wall,float height,U m,M t){
    t.o=center;arc(radius-wall,radius,-height*.5f,height*.5f,0,tau,m,6,t);
}
}
