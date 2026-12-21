#include "site.hpp"
#include "engine/geometry/surface.hpp"

namespace astra::north {
namespace {
using geometry::sheet;
constexpr float axle[]={-1.178f,1.122f};
constexpr float radius=.372f;
void wheels(Site& a,U group){
    const auto& f=a.f;
    Builder wheel("Cross ply / dish wheel");
    const V contour[]={{.207f,0,-.094f},{.269f,0,-.115f},{.331f,0,-.112f},{.36f,0,-.077f},{.362f,0,.066f},
        {.346f,0,.101f},{.279f,0,.121f},{.21f,0,.111f},{.19f,0,.063f}};
    sheet(wheel,36,17,true,f.black,[&](float u,float v){
        V c=geometry::spline<V>(contour,v);
        return polar(u*tau,c.x,c.z);
    });
    for(int j=0;j<34;++j)for(int k:{-1,1}){
        float angle=tau*(j+(k>0?.35f:0))/34;
        wheel.box(polar(angle,.362f,k*.044f),{.021f,.049f,.094f},f.dark,rz(angle)*rx(k*.32f));
    }
    wheel.tube(z*-.097f,z*.094f,.214f,f.steel,26);
    wheel.torus(.202f,.016f,f.cream,28,6,move(z*.105f));
    wheel.cone(z*.095f,z*.127f,.147f,.111f,f.cold,26);
    wheel.tube(z*.127f,z*.161f,.063f,f.cast,16);
    for(int i=0;i<5;++i){
        V p=polar(tau*i/5,.089f,.115f);
        wheel.tube(p,p+z*.033f,.017f,f.bolt,6);
        p=polar(tau*(i+.5f)/5,.158f,.089f);
        wheel.tube(p,p+z*.011f,.026f,f.dark,10);
    }
    U id=a.mesh(wheel);
    a.s.place(id,move({.284f,2.289f,-1.123f})*rx(-pi*.5f),group);
    Builder b("Ladder chassis and leaf springs");
    for(float ax:axle){
        V p{0,radius,ax};
        b.tube(p-x*.733f,p+x*.733f,.062f,f.cast,10);
        b.ball(p,.146f,f.cast);
        for(float s:{1.f,-1.f}){
            a.s.place(id,move({s*.758f,radius,ax})*ry(s*pi*.5f),group);
            for(int i=0;i<4;++i){
                V q=p+x*(s*.481f)+y*(.079f+.017f*i);
                float k=.479f+.055f*i;
                b.beam(q,q+y*.1f+z*k,.071f,.02f,f.cast,y);
                b.beam(q,q+y*.1f-z*k,.071f,.02f,f.cast,y);
            }
            b.box(p+V{s*.774f,-.042f,-.48f},{.29f,.39f,.041f},f.dark,rx(-.116f));
        }
    }
    b.box({0,.726f,0},{1.29f,.42f,4.046f},f.cast);
    for(float s:{-1.f,1.f})b.box({s*.46f,.568f,0},{.109f,.159f,4.185f},f.dark);
    a.add(b,group);
}
V side(float sign,float length,float height){
    float crown=.968f-.029f*sq((height-1.157f)*1.5f)-.05f*smooth(1.73f,1.996f,height);
    return {sign*crown,height,length};
}
V end(float sign,float x0,float height){
    float inset=sign>0?(.187f*smooth(1.315f,1.984f,height)+.079f*sq(x0)-.022f*smooth(.873f,1.196f,height)*(1-smooth(1.188f,1.364f,height))):.024f*sq(x0);
    return {x0,height,sign*(2.068f-inset)};
}
void body(Site& a,U group){
    const auto& f=a.f;
    Builder b("452 / pressed steel monocoque");
    for(float s:{-1.f,1.f}){
        auto foot=[](float l){
            float d=std::min(std::abs(l-axle[0]),std::abs(l-axle[1]));
            return std::max(.55f,.393f+std::sqrt(std::max(0.f,.455f*.455f-d*d)));
        };
        sheet(b,82,17,false,f.cold,[&](float u,float v){
            float l=mix(-1.848f,1.599f,u);
            return side(s,l,mix(foot(l),1.914f,v));
        });
        for(float h:{1.121f,1.16f,1.907f}){
            V p=side(s,-1.846f,h),q=side(s,1.603f,h);
            b.tube(p,q,h<1.9f?.012f:.025f,h<1.9f?f.steel:f.truss,7);
        }
        b.box({s*.773f,.955f,-.128f},{.38f,.2f,3.61f},f.cast);
        for(float ax:axle){
            std::array<V,27> lip;
            for(int i=0;i<27;++i){
                float l=ax+.439f*std::sin((i-13)*.118f);
                lip[i]=side(s,l,foot(l)+.01f);
            }
            b.sweep(lip,.024f,f.truss,6);
            sheet(b,26,1,false,f.dark,[&](float u,float v){
                return lip[size_t(u*26+.5f)]-x*(s*v*.269f);
            });
        }
        sheet(b,22,21,false,f.cold,[&](float u,float v){
            return end(s,(u-.5f)*(s>0?1.51f:1.63f),mix(.55f,1.913f,v));
        });
        for(float d:{-1.f,1.f}){
            sheet(b,11,21,false,f.cold,[&](float u,float v){
                float h=mix(.55f,1.913f,v);
                V p=side(d,s>0?1.599f:-1.848f,h),q=end(s,d*(s>0?.755f:.815f),h);
                float turn=u*pi*.5f;
                return V{q.x+(p.x-q.x)*std::cos(turn),h,p.z+(q.z-p.z)*std::sin(turn)};
            });
        }
        b.box({0,.573f,s*2.124f},{1.827f,.165f,.112f},f.cast);
        for(float k:{-1.f,1.f}){
            b.beam({.91f*k,.572f,s*2.127f},{k*.979f,.574f,s*1.981f},.097f,.16f,f.cast,y);
            b.box({k*.917f,.574f,s*1.914f},{.128f,.16f,.179f},f.cast);
        }
    }
    auto crown=[](float u,float v){
        float angle=tau*u;
        float a=std::copysign(std::pow(std::abs(std::cos(angle)),.199f),std::cos(angle));
        float d=std::copysign(std::pow(std::abs(std::sin(angle)),.199f),std::sin(angle));
        float r=std::cos(v*pi*.5f);
        return V{a*.952f*r,1.891f+.181f*std::sin(v*pi*.5f),d*1.991f*r-.08f};
    };
    sheet(b,60,14,true,f.cold,crown);
    sheet(b,60,9,true,f.drift,[&](float u,float v){
        V p=crown(u,.15f+v*.85f);
        p.y+=.015f+(.031f+.019f*std::sin(p.z*7)+.012f*std::sin(p.x*14))*smooth(.04f,.43f,v);
        return p;
    });
    a.add(b,group);
}
// Glazing and the gasket share the same contact curve on the pressed skin.
template<class Fn>
void light(Builder& b,const Finishes& f,float w,float h,float r,V out,Fn pt){
    auto perimeter=[&](float u){
        int i=int(u*4)%4;
        float a=tau*u;
        float dx=(i==0||i==3?1.f:-1.f)*(w*.5f-r),dy=i<2?h*.5f-r:r-h*.5f;
        return V{dx+std::cos(a)*r,dy+std::sin(a)*r,0};
    };
    // Include straight spans as well, so the centre of curved glass is clear.
    auto rim=[&](int i){
        float u=float((i%60)/15);
        int j=i%15;float part=std::min(1.f,j/6.f);
        V p=perimeter(u*.25f+std::min(.249999f,part*.25f));
        if(j>6)p=mix(p,perimeter((u+1)*.25f),float(j-6)/9);
        return p;
    };
    sheet(b,60,8,true,f.glass,[&](float u,float v){
        V t=rim(int(u*60+.5f))*(1-v);
        return pt(t.x,t.y)+out*.016f;
    });
    std::array<V,61> gasket;
    for(int i=0;i<=60;++i){
        V t=rim(i);
        gasket[i]=pt(t.x,t.y)+out*.019f;
    }
    b.sweep(gasket,.022f,f.black,6,false);
}
// A pressed cooling aperture with diverging sides, hot-wire mesh, a rolled
// border and a hinged intake above. Windshield rubber sits on the same skin
// as the cab, so its corner radii survive glancing angles.
void radiator(Builder& b,const Finishes& f){
    auto point=[](float u,float v){
        float w=.436f-.117f*v;
        return end(1,w*u,.653f+.295f*v)+z*.015f;
    };
    sheet(b,26,7,false,f.black,[&](float u,float v){return point(u*2-1,v);});
    for(float d:{-1.f,1.f}){
        for(int j=-27;j<=27;++j){
            auto strip=[&](float v){return j*.048f+.564f*v;};
            float lo=std::max(0.f,(-1.f-strip(0))/.564f);
            float hi=std::min(1.f,(1.f-strip(0))/.564f);
            if(hi-lo<.01f)continue;
            std::array<V,5> rib;
            for(int k=0;k<5;++k){
                float v=mix(lo,hi,k*.25f);
                rib[k]=point(d*strip(v),v)+z*(.005f+d*.0017f);
            }
            b.sweep(rib,.00265f,f.truss,4);
        }
        line(b,{point(d,0),point(d,.16f),point(d,.8f),point(d*.982f,.928f),
            point(d*.941f,.984f),point(d*.842f,1)},.018f,f.flange,9);
        b.beam(point(d*.023f,0)+z*.041f,point(d*1.055f,0)+z*.03f,.041f,.035f,f.flange,y);
        V lip{.389f*d,.678f,2.154f};
        b.tube(lip-z*.071f,lip,.042f,f.cast);
        b.tube(lip,lip+z*.016f,.024f,f.bolt,6);
    }
    std::array<V,16> arch;
    for(int j=0;j<16;++j)arch[j]=point((j/15.f-.5f)*1.721f,1);
    b.sweep(arch,.018f,f.flange,9);
    b.box({0,1.045f,2.083f},{.485f,.114f,.039f},f.dark);
    b.box({0,1.057f,2.107f},{.454f,.104f,.034f},f.cold,rx(-.063f));
    b.tube({-.193f,1.105f,2.119f},{.193f,1.105f,2.119f},.008f,f.steel,8);
    b.torus(.024f,.0047f,f.bolt,18,6,move({0,1.223f,2.081f}));
    for(float d:{-1.f,1.f}){
        line(b,{{0,1.223f,2.087f},{d*.039f,1.242f,2.087f},{d*.084f,1.246f,2.086f}},.006f,f.bolt);
        b.tube({d*.484f,.629f,2.166f},{d*.484f,.499f,2.184f},.022f,f.flange);
        b.box({d*.679f,.546f,2.163f},{.384f,.089f,.054f},f.truss,ry(d*.054f));
    }
}
void lampAndBlade(Builder& b,const Finishes& f,float s){
    V p=end(1,s*.627f,1.033f);
    b.cone(p-z*.039f,p+z*.036f,.153f,.126f,f.cold,28);
    b.tube(p+z*.025f,p+z*.057f,.119f,f.dark,28);
    b.torus(.105f,.009f,f.bolt,26,6,move(p+z*.059f));
    // Fluted diffuser and centre cap.
    sheet(b,36,12,true,f.cream,[&](float u,float v){
        V pos=polar(u*tau,.097f*(1-v));
        pos.z+=.059f+.021f*(2-v)*v+.0017f*std::sin(pos.x*472.f);
        return p+pos;
    });
    b.tube(p+z*.072f,p+z*.083f,.023f,f.truss,12);
    b.torus(.087f,.003f,f.bolt,28,4,move(p+z*.069f));
    V amber=end(1,s*.681f,.777f);
    b.tube(amber-z*.014f,amber+z*.034f,.071f,f.truss,18);
    b.cone(amber+z*.034f,amber+z*.059f,.061f,.042f,f.pipe,18);
    V pivot=end(1,s*.536f,1.304f)+z*.017f;
    V knuckle=end(1,s*.288f,1.432f)+z*.061f;
    b.tube(pivot-z*.019f,pivot+z*.028f,.024f,f.cast,8);
    b.tube(pivot+z*.025f,knuckle,.009f,f.cast,6);
    std::array<V,12> blade;
    for(int j=0;j<12;++j){
        float t=j/11.f;
        blade[j]=end(1,s*(.081f+.418f*t),1.491f-.119f*t)+z*.038f;
    }
    b.sweep(blade,.012f,f.black,5);
    for(int j:{2,9})b.beam(knuckle,blade[j],.011f,.008f,f.truss,y);
    // A line of old snow caught below the parked blade.
    sheet(b,34,4,false,f.drift,[&](float u,float v){
        float h=.042f*(.78f+.14f*std::cos(28*u)+.16f*std::sin(11*u+s*2))*
                std::max(0.f,std::sin(pi*u));
        return end(1,s*(.033f+u*.746f),1.321f+v*h)+z*(.023f+.015f*std::sin(v*pi));
    });
}
// A small, fictitious stamped fleet number with mounting washers.
void tag(Builder& b,const Finishes& f,float s){
    const V origin{0,.577f,s*2.194f};
    b.box(origin,{.506f,.138f,.022f},f.dark);
    b.box(origin+z*(s*.012f),{.481f,.118f,.009f},f.cream);
    for(float d:{-1.f,1.f}){
        V boss=origin+x*(d*.224f);
        b.tube(boss,boss+z*(s*.021f),.009f,f.cast,6);
    }
    constexpr int digits[]={0x3f,0x6d,0x06,0x5b,0x7d,0x66};
    constexpr V2 start[]={{-1,1},{1,1},{1,0},{1,-1},{-1,-1},{-1,0},{-1,0}};
    constexpr V2 finish[]={{1,1},{1,0},{1,-1},{-1,-1},{-1,0},{-1,1},{1,0}};
    for(int i=0;i<6;++i){
        V base=origin+V{s*((i-2.5f)*.061f+(i>3?.016f:0)),0,s*.019f};
        auto pt=[&](V2 q){return base+V{.017f*s*q.x,.036f*q.y,0};};
        for(int j=0;j<7;++j)if(digits[i]&(1<<j))
            b.tube(pt(start[j]),pt(finish[j]),.005f,f.cast,5);
    }
}
void detail(Site& a,U group){
    auto& f=a.f;
    Builder b("452 / glazing, pressed vents and luggage carrier");
    light(b,f,1.606f,.496f,.077f,z,[](float u,float v){return end(1,u,v+1.591f);});
    for(float s:{-1.f,1.f}){
        V outer=x*s;
        for(float d:{-1.287f,-.284f,.974f}){
            float w=d>0?1.018f:.773f;
            light(b,f,w,.471f,.056f,outer,[&](float u,float v){return side(s,d+u,1.518f+v);});
            float cut=d+(d>0?.182f:0);
            V p=side(s,cut,1.29f)+outer*.029f;
            b.beam(p,p+y*.48f-outer*.014f,.029f,.026f,f.steel,outer);
        }
        for(float d:{-1.786f,-.782f,.281f,1.586f}){
            std::array<V,9> edge;
            for(int j=0;j<9;++j)edge[j]=side(s,d,.598f+.158f*j);
            b.sweep(edge,.009f,f.dark,5);
        }
        for(float d:{.048f,.548f})b.box(side(s,d,1.063f)+outer*.016f,{.056f,.05f,.162f},f.bolt);
        for(int j=0;j<7;++j){
            float d=-1.724f+.048f*j;
            b.box(side(s,d,.973f),{.022f,.191f,.022f},f.cast);
        }
        lampAndBlade(b,f,s);
        // Sliding vents, latches and the side step below the driver's door.
        for(float h:{.914f,1.792f}){
            V pivot=side(s,1.574f,h)+outer*.021f;
            b.tube(pivot-y*.034f,pivot+y*.034f,.021f,f.truss,8);
            b.box(pivot,{.02f,.048f,.119f},f.cold);
        }
        b.box(side(s,.762f,.488f)+outer*.018f,{.147f,.027f,.574f},f.truss);
        for(float l:{.56f,.951f})b.beam({s*.623f,.59f,l},side(s,l,.479f),.034f,.038f,f.cast,y);
        V l=side(s,1.549f,1.216f);
        line(b,{l,l+V{.218f*s,.069f,0},l+V{.262f*s,.443f,0}},.016f,f.cast);
        b.box(l+V{s*.26f,.282f,.015f},{.137f,.246f,.048f},f.cast,ry(-s*.36f));
        b.box(l+V{s*.262f,.282f,-.009f},{.115f,.217f,.031f},f.pane,ry(-s*.36f));
        light(b,f,.639f,.443f,.061f,-z,[&](float u,float v){return end(-1,u+s*.421f,1.519f+v);});
        b.box(end(-1,.777f*s,.816f),{.109f,.25f,.074f},f.cast);
        b.box(end(-1,.777f*s,.816f)-z*.043f,{.076f,.184f,.028f},f.pane);
        for(float h:{.839f,1.261f,1.787f}){
            V block=end(-1,.813f*s,h)-z*.012f;
            b.box(block,{.106f,.027f,.037f},f.flange);
            b.tube(block-y*.031f,block+y*.031f,.018f,f.cast,6);
        }
        b.box({s*.783f,2.209f,-.425f},{.034f,.03f,2.627f},f.cast);
        for(float d:{-1.716f,-.481f,.868f}){
            b.tube({s*.783f,2.155f,d},{s*.783f,2.292f,d},.011f,f.flange,6);
            b.beam({s*.93f,1.912f,d},{s*.78f,2.21f,d},.032f,.03f,f.truss);
            b.box({0,2.206f,d+s*.007f},{1.573f,.028f,.02f},f.cast);
        }
    }
    for(float s:{-1.f,1.f}){
        line(b,{{.78f*s,2.159f,.87f},{.78f*s,2.259f,.87f},{.78f*s,2.294f,.825f},
                {.78f*s,2.294f,-1.679f},{.78f*s,2.263f,-1.716f},{.78f*s,2.159f,-1.716f}},.014f,f.truss);
        tag(b,f,s);
    }
    for(float d:{-1.716f,.868f})b.tube({-.78f,2.219f,d},{.78f,2.219f,d},.016f,f.truss,7);
    b.tube({.284f,2.158f,-1.123f},{.284f,2.495f,-1.123f},.021f,f.steel,8);
    b.box({.284f,2.473f,-1.123f},{.264f,.024f,.061f},f.flange,ry(.34f));
    for(int i=0;i<16;++i)b.box({0,2.157f,-1.709f+i*.171f},{1.612f,.036f,.041f},f.truss);
    b.box({0,1.22f,-2.071f},{.017f,1.34f,.022f},f.dark);
    b.box({-.128f,1.108f,-2.09f},{.126f,.036f,.048f},f.cast);
    b.box({-.11f,1.11f,-2.122f},{.169f,.02f,.016f},f.steel);
    radiator(b,f);
    a.add(b,group,{},8);
}
}
void Site::van(){
    U parked=s.group("Geodesy motor pool",root,move({-26.46f,.045f,15.61f})*ry(1.149f));
    wheels(*this,parked);body(*this,parked);detail(*this,parked);
}
}
