#pragma once
#include "engine/geometry/builder.hpp"
#include <initializer_list>

namespace astra::north {
constexpr V x{1,0,0}, y{0,1,0}, z{0,0,1};
constexpr V station{-26,0,0}, hill{97,17,-188}, field{-243,5,-306};
constexpr float axis=34.f, azimuth=59.f, altitude=31.f;
constexpr float focus=23.68f, vertex=11.8f;
inline float surfaceZ(float r){return vertex+r*r/(4*focus);}
inline V ground(float angle,float radius,float level){return {radius*std::cos(angle),level,radius*std::sin(angle)};}
inline M facing(V pos,float angle){return move(pos)*ry(-angle);}
struct Finishes {
    U snow,bank,drift,plough,slush,earth,tar,lichen,pine,bough,twig,birch;
    U bolt,steel,truss,flange,cast,oxide,pipe,white,cream,cold,dark,black;
    U lamp,glow,beacon,glass,pane,stone,cut,shutter,sill,plinth,granite,statue;
    std::array<U,8> panel;
    explicit Finishes(Scene&,float lamps);
};
struct Site {
    Scene& s;
    const Generator& g;
    std::stop_token stop;
    Finishes f;
    U root,foundation,yaw,tilt,passage=none;
    Site(Scene&,const Generator&,std::stop_token);
    void check()const{if(stop.stop_requested())throw std::runtime_error("Cancelled observatory construction");}
    U mesh(Builder& b){check();return s.asset(b.take());}
    U add(Builder& b,U parent,M tr={},float minimum=0){
        U i=s.place(mesh(b),tr,parent);s.objects[i].minFootprint=minimum;return i;
    }
    void obstruction(U parent,V p,float scale,float offset,int cycles=23);
    void cameras();
    void bearings();
    void reflector();
    void van();
    void utilities();
    void cemetery();
    U building(U parent,M pose,std::string name,int bays,int depth,int levels,bool ruin,U seed,bool portico=false);
    void works();
    void aircraft();
    void array();
    void monument();
    void forest();
    void land();
    U basin=none;
    int resolution=0;
    float survey(float u,float v)const;
    float road(float d)const;
    float height(float u,float v)const;
};
inline void line(Builder& b,std::initializer_list<V> p,float r,U mat,int n=6){
    b.sweep(std::span<const V>(p.begin(),p.size()),r,mat,n);
}
void rails(Builder&,V a,V b,const Finishes&,float height=1.05f,float spacing=1.9f);
void stair(Builder&,V base,V landing,float width,const Finishes&);
void ladder(Builder&,V low,V high,V sideways,const Finishes&,bool cage=true);
void window(Builder&,M frame,float w,float h,int nx,int ny,const Finishes&,U glass,bool bars=false);
}
