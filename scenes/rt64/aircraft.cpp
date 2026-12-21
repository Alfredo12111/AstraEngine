#include "site.hpp"
#include "engine/geometry/surface.hpp"

namespace astra::north {
namespace {
using geometry::sheet;
using geometry::loft;
constexpr V fly{.962964f,0,.26963f},lead{141,257,-353};
constexpr float span=25.55f;
constexpr float sweep(float h){return 10.74f-.666f*h;}
constexpr float chord(float h){return 8.79f-.253f*h;}
V wing(float sign,float t,float along,bool underside){
    float h=1.12f+t*(span-1.12f);
    float depth=chord(h);
    // Rounded nose and thin trailing edge of a cambered, twisted section.
    float q=std::max(0.f,along);
    float shape=1.485f*std::sqrt(q)-.631f*q-1.758f*q*q+1.421f*q*q*q-.507f*sq(q*q);
    float camber=depth*(.071f*q*(1-q)+.026f*(q-.3f)*t);
    float thickness=(.15f-.059f*t)*depth*shape;
    float height=.175f-.67f*t+camber+(underside?-thickness:thickness);
    return {sign*h,height,sweep(h)-depth*q};
}
U airplane(Site& a){
    auto& f=a.f;
    Builder b("Tu-95 / pressure hull and lifting surfaces");
    using geometry::Section;
    const Section hull[]={
        {{0,.627f,-24.8f},.057f,.053f},{{0,.637f,-23.82f},.483f,.487f},
        {{0,.54f,-19.37f},.648f,.719f},{{0,.26f,-14.02f},.932f,1.126f},
        {{0,.128f,-10.78f},1.217f,1.386f},{{0,0,-6.65f},1.433f,1.598f},
        {{0,0,-1.41f},1.517f,1.687f},{{0,.025f,6.53f},1.517f,1.687f},
        {{0,.028f,13.79f},1.482f,1.653f},{{0,.086f,16.63f},1.409f,1.598f},
        {{0,.17f,18.38f},1.29f,1.491f},{{0,.021f,19.42f},1.149f,1.123f},
        {{0,-.119f,20.96f},.931f,.939f},{{0,-.179f,22.047f},.661f,.69f},
        {{0,-.17f,22.85f},.21f,.254f},{{0,-.165f,22.973f},.019f,.017f}};
    geometry::sections(b,x,hull,f.panel[4],34,72,[](float angle,float,V p){
        // Flatten the keel.
        if(std::sin(angle)<-.81f)p.y=-.81f+.83f*(p.y+.81f);
        return p;
    });
    b.cone({0,-.165f,22.58f},{0,-.165f,24.71f},.103f,.026f,f.flange,8);
    loft(b,x,{{{0,-.15f,19.68f},1.135f,1.04f},{{0,-.16f,21.47f},.89f,.896f},
        {{0,-.164f,22.33f},.619f,.61f},{{0,-.167f,22.968f},.162f,.17f}},f.cast,22,12);
    for(int i=3;i<29;++i){
        auto st=geometry::spline<Section>(hull,i/33.f);
        M m=move(st.p)*scale({st.a*1.006f,st.b*1.004f,1});
        b.torus(1,.015f,f.cold,26,4,m);
    }
    // Raised flight deck glazing wraps to the side windows. Glint strips
    // and dark transverse joints stay attached to the swept airfoil.
    loft(b,x,{{{0,1.13f,13.83f},.64f,.48f},{{0,1.121f,16.76f},1.06f,.82f},
        {{0,1.211f,18.04f},1.033f,.74f},{{0,1.042f,19.42f},.81f,.31f},
        {{0,.786f,19.81f},.53f,.106f}},f.steel,24,13);
    for(float side:{-1.f,1.f}){
        V bottom[]={{.015f*side,1.22f,19.58f},{.814f*side,1.115f,19.14f},
                    {1.158f*side,1.075f,18.261f},{1.216f*side,.994f,17.37f},{1.259f*side,.93f,16.55f}};
        V roof[]={{.016f*side,1.887f,18.51f},{.712f*side,1.873f,18.34f},
                  {.941f*side,1.729f,17.974f},{1.001f*side,1.621f,17.23f},{1.027f*side,1.578f,16.58f}};
        for(int j=0;j<4;++j){
            b.quad(bottom[j],roof[j],roof[j+1],bottom[j+1],f.black);
            b.tube(bottom[j],roof[j],.054f,f.cream,6);
            b.tube(roof[j],roof[j+1],.059f,f.panel[5],6);
        }
        for(float d:{15.f,14.1f,9.76f,8.881f,-6.84f}){
            V p{1.462f*side,.358f,d};
            b.tube(p-x*(side*.09f),p+x*(side*.026f),.201f,f.cast,12);
            b.tube(p+x*(side*.027f),p+x*(side*.07f),.132f,f.glass,10);
        }
        for(bool underside:{true,false}){
            auto p=[&](float t,float h){return wing(side,t,h,underside);};
            sheet(b,27,19,false,underside?f.flange:f.panel[3],[&](float u,float v){return p(u,v*v);});
            for(float q:{.161f,.724f,.862f}){
                for(int i=0;i<10;++i)b.tube(p(i*.1f,q),p((i+1)*.1f,q),q>.72f?.036f:.022f,f.flange,5,false);
            }
            for(int i=1;i<12;++i){
                float t=i/12.f;
                for(int j=0;j<7;++j)b.tube(p(t,j/7.f),p(t,(j+1)/7.f),.018f,f.cold,4,false);
                if(i>7)b.tube(p(t,.73f),p(t,.994f),.036f,f.truss,4,false);
            }
        }
        for(int i=0;i<14;++i){
            auto close=[&](int j,bool lower){return wing(side,1,j/14.f,lower);};
            b.quad(close(i,false),close(i+1,false),close(i+1,true),close(i,true),f.cold);
        }
        // Tailplane with swept leading edge, elevator and a solid tip cap.
        auto plane=[&](float t,float h,float v){
            return V{side*(.46f+7.13f*t),.91f+.24f*t+v*(.18f-.112f*t)*std::sin(h*pi),
                     -14.23f-6.91f*t-(4.47f-2.41f*t)*h};};
        for(float v:{-1.f,1.f})sheet(b,9,9,false,f.cold,[&](float t,float u){return plane(t,u,v);});
        b.tube(plane(0,.731f,1),plane(1,.731f,1),.047f,f.flange,6);
        b.tube(plane(1,0,0),plane(1,1,0),.092f,f.flange,8);
    }
    auto rudder=[&](float t,float h,float side){
        float breadth=mix(8.22f,2.08f,smooth(0,1,t));
        return V{side*(.44f-.33f*t)*std::sin(h*pi),1.07f+7.51f*t,-11.63f-9.68f*t-breadth*h};};
    for(float side:{-1.f,1.f}){
        sheet(b,15,11,false,f.panel[2],[&](float t,float h){return rudder(t,h,side);});
        for(int i=0;i<10;++i)b.tube(rudder(i*.1f,.747f,side),rudder((i+1)*.1f,.747f,side),.032f,f.flange,4,false);
    }
    b.tube(rudder(1,0,0),rudder(1,1,0),.192f,f.cast,9);
    b.tube({0,1.34f,-9.17f},{0,1.71f,-14.4f},.21f,f.cold,8);
    for(float sign:{-1.f,1.f})for(int j=0;j<2;++j){
        float dx=j?12.43f:6.74f;V p{sign*dx,-.12f,sweep(dx)+.4f};
        float rear=j?-7.54f:-11.93f;
        Builder casing("Engine");
        loft(casing,x,{{{0,.01f,rear},.025f,.021f},{{0,.03f,rear+1.47f},j?.481f:.87f,j?.406f:.782f},
            {{0,.03f,-5.21f},j?.62f:1.015f,j?.599f:.937f},{{0,0,-2.14f},.779f,.819f},
            {{0,0,.63f},.711f,.795f},{{0,0,3.861f},.654f,.681f},
            {{0,.073f,5.21f},.521f,.543f},{{0,.113f,5.681f},.477f,.482f}},f.panel[5],22,27);
        casing.tube(z*4.79f+y*.081f,z*5.97f+y*.088f,.529f,f.cast,20);
        for(float d:{-4.21f,-.82f,1.22f,2.14f,3.911f})casing.torus(d>0?.709f:.813f,.033f,f.truss,22,5,move(z*d));
        casing.box({0,-.674f,1.84f},{.592f,.269f,1.949f},f.steel);
        casing.box({0,-.679f,2.846f},{.485f,.213f,.077f},f.black);
        for(float d:{-1.f,1.f})casing.tube({d*.672f,-.24f,-.34f},{d*.76f,-.27f,-1.46f},.15f,f.flange,9);
        casing.cone(z*5.96f+y*.088f,z*7.47f+y*.088f,.511f,.046f,f.cold,16);
        b.append(casing.take(),move(p));
    }
    return a.mesh(b);
}

U rotor(Site& a,bool coarse,int direction){
    auto& f=a.f;
    Builder b("Counter-rotating propeller");
    b.tube(-z*.141f,z*.136f,.554f,f.steel,16);
    // At less than 40 rows the fast tips sweep over most of a quadrant
    // during one exposure. Keep a narrow open centre and integrate the tips
    // into two staggered annular segments, without alpha or screen sprites.
    if(coarse){
        for(int i=0;i<4;++i){
            float start=i*pi*.5f;
            b.arc(.491f,1.37f,-.043f,.043f,start,start+1.04f,f.flange,4);
            b.arc(1.369f,2.79f,-.029f,.029f,start+.11f,start+1.49f,f.cold,7);
        }
        b.torus(2.758f,.039f,f.steel,40,4);
    }else{
        for(int j=0;j<4;++j){
            float start=j*pi*.5f;
            sheet(b,13,15,true,f.cast,[&](float u,float v){
                float angle=u*tau;
                float twist=direction*(1.19f-.92f*v);
                float swept=direction*(.24f*v*v-.07f);
                float chordK=.163f+.115f*std::sin(v*pi)-.066f*v;
                V p{.32f+2.49f*v,swept+std::cos(angle)*chordK*std::cos(twist),
                    std::sin(angle)*.065f+std::cos(angle)*chordK*std::sin(twist)};
                return rz(start).vec(p);
            });
            M m=rz(start);
            b.box(m.vec({2.722f,direction*.147f,0}),{.097f,.193f,.086f},f.cream,m*rx(direction*.31f));
        }
    }
    return a.mesh(b);
}
}
void Site::aircraft(){
    Motion track;track.driver=Driver::Transit;track.travel=fly*107.f;
    passage=s.group("High passage",root,move(lead),track);
    U body=airplane(*this),nearProp[2],blur[2];
    for(int k=0;k<2;++k){
        nearProp[k]=rotor(*this,false,k?1:-1);blur[k]=rotor(*this,true,k?1:-1);
    }
    M orientation{unit(cross(y,fly)),y,unit(fly),{}};
    int index=0;
    for(V delta:{V{},V{-69,-21,-88},V{-143,6,28}}){
        U fuselage=s.group("Tu-95 "+std::to_string(index+1),passage,move(delta)*orientation*rz(radians(1.5f-1.6f*index)));
        s.place(body,{},fuselage);s.trails[index]=fuselage;
        for(float side:{-1.f,1.f})for(int j=0;j<2;++j)for(int k=0;k<2;++k){
            float dx=j?12.43f:6.74f;
            V pos{side*dx,-.032f,sweep(dx)+6.42f+k*.454f};
            Motion spin;spin.driver=Driver::Rotor;
            spin.radiansPerSecond=(k?1.f:-1.f)*tau*(8.22f+index*.043f+j*.03f);
            U prop=s.group(k?"Forward rotor":"Aft rotor",fuselage,move(pos)*rz((k+.14f*j)*pi*.25f),spin);
            auto& o=s.objects[s.place(nearProp[k],{},prop)];
            o.medium=blur[k];o.coarse=blur[k];
        }
        ++index;
    }
}
}
