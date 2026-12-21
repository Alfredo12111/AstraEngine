#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

namespace astra {
using U = std::uint32_t;
using I = std::int32_t;
using Size = std::size_t;
constexpr float pi = 3.14159265358979323846f, tau = 2*pi;
constexpr U none = 0xffffffffu;
constexpr float farClip = 1.e7f;
inline float radians(float deg) { return deg * (pi/180); }
inline float sat(float v) { return std::clamp(v,0.f,1.f); }
inline float sq(float v) {return v*v;}
inline float fract(float v) {return v-std::floor(v);}
inline float smooth(float a,float b,float x) {float u=sat((x-a)/(b-a));return u*u*(3-2*u);}
template<class T> inline T mix(T a,T b,float t){return a+(b-a)*t;}
struct V2 {float x=0,y=0;};
struct V {
    float x=0,y=0,z=0;
    constexpr V()=default;
    constexpr explicit V(float v):x(v),y(v),z(v){}
    constexpr V(float a,float b,float c):x(a),y(b),z(c){}
    constexpr float& operator[](int i) {return i==0?x:i==1?y:z;}
    constexpr float operator[](int i)const{return i==0?x:i==1?y:z;}
    constexpr V operator-()const{return {-x,-y,-z};}
    constexpr V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    constexpr V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    constexpr V operator*(float b)const{return {x*b,y*b,z*b};}
    constexpr V operator*(V b)const{return {x*b.x,y*b.y,z*b.z};}
    constexpr V operator/(float b)const{return *this*(1.f/b);}
    V& operator+=(V b){return *this=*this+b;}
    V& operator-=(V b){return *this=*this-b;}
    V& operator*=(V b){return *this=*this*b;}
    V& operator*=(float b){return *this=*this*b;}
};
constexpr V operator*(float a,V b){return b*a;}
constexpr float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len2(V a){return dot(a,a);}
inline float length(V a){return std::sqrt(len2(a));}
inline V unit(V a,V fallback={0,1,0}){float t=len2(a);return t>1e-20f?a/std::sqrt(t):fallback;}
inline V minv(V a,V b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
inline V maxv(V a,V b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
inline V absV(V a){return {std::abs(a.x),std::abs(a.y),std::abs(a.z)};}
inline float peak(V a){return std::max(a.x,std::max(a.y,a.z));}
inline float luma(V a){return dot(a,{.2126f,.7152f,.0722f});}
inline bool valid(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline V reflect(V d,V n){return d-n*(2*dot(d,n));}
inline V tangent(V n){return unit(cross(std::abs(n.z)<.92f?V{0,0,1}:V{0,1,0},n),{1,0,0});}
inline V polar(float a,float radius=1,float z=0){return {radius*std::cos(a),radius*std::sin(a),z};}
struct alignas(16) F4 {
    V xyz;float w=0;
    constexpr F4()=default;
    constexpr F4(V v,float t=0):xyz(v),w(t){}
    constexpr F4(float x,float y,float z,float t):xyz(x,y,z),w(t){}
};
struct alignas(16) U4 {U x=0,y=0,z=0,w=0;};
static_assert(sizeof(V)==12&&sizeof(F4)==16&&sizeof(U4)==16);

struct M {
    V x{1,0,0},y{0,1,0},z{0,0,1},o{};
    V vec(V p) const {return x*p.x+y*p.y+z*p.z;}
    V transpose(V p) const{return {dot(x,p),dot(y,p),dot(z,p)};}
    V point(V p) const{return vec(p)+o;}
    M operator*(const M& b)const{return {vec(b.x),vec(b.y),vec(b.z),point(b.o)};}
    float det()const{return dot(x,cross(y,z));}
    M inverse()const{
        V a=cross(y,z),b=cross(z,x),c=cross(x,y);
        float d=dot(x,a);
        if(std::abs(d)<1e-15f||!std::isfinite(d))throw std::runtime_error("Singular transform");
        a=a/d;b=b/d;c=c/d;
        M out={{a.x,b.x,c.x},{a.y,b.y,c.y},{a.z,b.z,c.z},{}};
        out.o=out.vec(-o);return out;
    }
    std::array<F4,3> rows()const{return {F4(x.x,y.x,z.x,o.x),F4(x.y,y.y,z.y,o.y),F4(x.z,y.z,z.z,o.z)};}
};
inline M move(V v){M r;r.o=v;return r;}
inline M scale(V s){return {{s.x,0,0},{0,s.y,0},{0,0,s.z},{}};}
inline M rotate(V n,float a){
    n=unit(n);float c=std::cos(a),s=std::sin(a);
    auto turn=[&](V v){return v*c+cross(n,v)*s+n*(dot(n,v)*(1-c));};
    return {turn({1,0,0}),turn({0,1,0}),turn({0,0,1}),{}};
}
inline M rx(float r){return rotate({1,0,0},r);}
inline M ry(float r){return rotate({0,1,0},r);}
inline M rz(float r){return rotate({0,0,1},r);}
inline M basisZ(V z,V origin={}){z=unit(z);V x=tangent(z);return {x,cross(z,x),z,origin};}
struct Aabb {
    V lo{1.e30f},hi{-1.e30f};
    void expand(V p){lo=minv(lo,p);hi=maxv(hi,p);}
    void expand(Aabb b){lo=minv(lo,b.lo);hi=maxv(hi,b.hi);}
    V center()const{return (lo+hi)*.5f;}
    V size()const{return hi-lo;}
    float area()const{V d=maxv(size(),V(0));return d.x*(d.y+d.z)+d.y*d.z;}
    Aabb transformed(const M& m)const{
        V c=m.point(center()),r=size()*.5f;
        V e=absV(m.x)*r.x+absV(m.y)*r.y+absV(m.z)*r.z;
        return {c-e,c+e};
    }
};
struct Ray { V o,d; };
inline float offsetSize(V p){return std::max(.00018f,peak(absV(p))*7.5e-7f);}
inline V offsetOrigin(V p,V normal,V dir){return p+normal*(offsetSize(p)*(dot(normal,dir)<0?-1:1));}
inline U hash32(U h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);}
inline float uniform(U key){return float(hash32(key)>>8)*(1.f/16777216.f);}
struct Rng {
    U key;
    float value(){key+=0x9e3779b9u;return uniform(key);}
    V hemi(V n){
        float a=value()*tau,r2=value();V x=tangent(n),y=cross(n,x);
        return (x*std::cos(a)+y*std::sin(a))*std::sqrt(r2)+n*std::sqrt(1-r2);
    }
};
struct Camera {
    V eye{},target{0,0,-1},up{0,1,0};
    float fov=55,ortho=0;
    // Optional reference for a turntable-style inspection of a moving group.
    U inspection=none;
};
struct View {
    V eye,right,up,forward;
    float halfX=1,halfY=1,ortho=0;
    int cols=0,rows=0;
    U inspection=none;
    View()=default;
    View(Camera cam,int w,int h,float cellAspect):eye(cam.eye),ortho(cam.ortho),cols(w),rows(h),inspection(cam.inspection){
        if(w<1||h<1||w>2048||h>1024||w*h>524288||!std::isfinite(cellAspect)||cellAspect<=0||cellAspect>32||
           !std::isfinite(cam.fov)||cam.fov<1||cam.fov>175||!std::isfinite(cam.ortho)||cam.ortho<0||
           !valid(cam.eye)||!valid(cam.target)||!valid(cam.up)||len2(cam.target-eye)<1.e-14f||len2(cam.up)<1.e-14f)
            throw std::runtime_error("Invalid camera or projection dimensions");
        forward=unit(cam.target-eye,{0,0,-1});
        right=unit(cross(forward,cam.up),tangent(forward));up=cross(right,forward);
        halfY=ortho>0?.5f*ortho:std::tan(radians(cam.fov*.5f));
        halfX=halfY*float(w)/(float(h)*cellAspect);
    }
    Ray ray(float x,float y)const{
        V v=right*((2*x/cols-1)*halfX)+up*((1-2*y/rows)*halfY);
        return ortho>0?Ray{eye+v,forward}:Ray{eye,unit(v+forward)};
    }
    V project(V p)const{
        V d=p-eye;float z=dot(d,forward),k=ortho>0?1:1/std::max(z,1.e-6f);
        return {(.5f+.5f*dot(d,right)*k/halfX)*cols,(.5f-.5f*dot(d,up)*k/halfY)*rows,z};
    }
};
}
