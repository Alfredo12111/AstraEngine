#include "site.hpp"
#include "engine/geometry/surface.hpp"
#include "engine/environment/atmosphere.hpp"

namespace astra::north {
using exterior::field2;
using geometry::patch;
float Site::road(float d)const{
    return -18.64f+22.4f*smooth(6,60,d)+3.77f*std::sin((d-14)*.046f)
        +8.6f*smooth(107,155,d)-19.37f*smooth(159,231,d);
}
float Site::height(float u,float v)const{
    float r=std::sqrt(u*u+v*v);
    float a=exterior::relief(u,v,s.terrain);
    float rough=.8f*field2(u*.119f,v*.078f)+.33f*field2(u*.32f,v*.28f)-.55f;
    float fold=field2(u*.0208f,v*.014f)-.5f;
    float shelter=smooth(41,184,r);
    a+=rough*(.36f+1.34f*shelter)+fold*(.51f+8.46f*shelter);
    a+=smooth(384,1032,r)*(11.7f+29.4f*field2(u*.003f,v*.0032f));
    // A cut-in service road, a raised grassy barrow, and old level aprons.
    float estate=smooth(58,94,std::max(std::abs(u+2.f),std::abs(v)));
    a=mix(.04f*rough-.042f,a,estate);
    float monument=std::sqrt(sq(u-hill.x)+sq(v-hill.z));
    a=mix(hill.y+rough*.31f*smooth(23,46,monument),a,smooth(22,85,monument));
    float yard=std::max(std::abs(u-66.f)*.94f,std::abs(v+86.f));
    a=mix(-.035f+rough*.28f,a,smooth(43,69,yard));
    // The cut through the ridge keeps both rows of splayed supports above snow.
    float chainage=(u-field.x)*.98085f+(v-field.z)*.19475f;
    float across=(v-field.z)*.98085f-(u-field.x)*.19475f;
    float cut=(1-smooth(17.f,47.f,std::abs(across)))*(1-smooth(285.f,323.f,std::abs(chainage)));
    a=mix(a,std::min(a,10.45f+.62f*rough),cut);
    float route=std::abs(u-road(v));
    float along=.22f*std::sin(v*.061f)+.082f*std::sin(v*.136f);
    a=mix(a,along-.129f+.036f*rough,(1-smooth(4.3f,13.f,route))*smooth(8.f,21.f,v)*(1-smooth(186.f,287.f,v)));
    return a;
}
namespace {
void serviceRoad(Site& a,U parent){
    auto& f=a.f;
    constexpr int n=232;
    // Each shoulder is a cross-section, including the drainage cut, the
    // plough's dirty crest, the crown of the lane and two compacted ruts.
    struct Sample {float offset,level;U material;};
    const Sample section[]{
        {-7.32f,-.93f,f.drift},{-5.61f,.064f,f.snow},{-4.58f,.36f,f.snow},{-4.01f,.575f,f.drift},
        {-3.62f,.503f,f.plough},{-3.16f,.25f,f.plough},{-2.95f,.177f,f.slush},
        {-2.78f,.208f,f.plough},{-2.47f,.188f,f.drift},{-1.267f,.236f,f.plough},
        {-1.12f,.185f,f.slush},{-.844f,.176f,f.plough},{-.71f,.241f,f.drift},
        {-.233f,.265f,f.snow},{.07f,.26f,f.drift},{.558f,.244f,f.plough},
        {.741f,.175f,f.slush},{1.094f,.188f,f.plough},{1.31f,.224f,f.drift},
        {2.34f,.219f,f.plough},{2.67f,.192f,f.slush},{2.88f,.177f,f.plough},
        {3.2f,.229f,f.drift},{3.53f,.485f,f.plough},{3.87f,.674f,f.snow},
        {4.39f,.511f,f.snow},{5.84f,.114f,f.drift},{7.22f,-.88f,f.drift}};
    constexpr int across=int(std::size(section))-1;
    auto pos=[&](float u,float v){
        int i=int(u*across+.5f);
        float d=14.f+196.f*v,dx=section[i].offset;
        float bank=smooth(3.21f,4.18f,std::abs(dx));
        float irregular=field2(i*.37f,d*.476f)-.5f;
        float laneX=a.road(d)+dx+.131f*std::sin(d*.21f)+.073f*std::sin(.36f*d+dx)+irregular*mix(.067f,.72f,bank);
        float h=a.height(a.road(d),d)+section[i].level+irregular*mix(.038f,.45f,bank);
        h+=.39f*bank*(field2(d*.19f,dx)-.5f);
        return V{laneX,h,d};
    };
    auto mat=[&](float u,float v){int i=int(u*across);U m=section[i].material;
        if(m==f.slush&&field2(v*49.3f,float(i))>.68f)m=f.tar;
        if(m==f.snow&&field2(v*124.f,float(i))>.76f)m=f.drift;
        return m;};
    a.s.place(a.s.asset(patch("Access road / snow crossfall",across,n,false,pos,mat)),{},parent);
    Builder markers("Distance posts and tire impressions");
    Rng gen{a.g.seed^34119u};
    for(int i=0;i<16;++i){
        float d=24+i*11.56f;
        for(float sign:{-1.f,1.f}){
            if((i%7==2&&sign<0)||gen.value()>.94f)continue;
            V base{a.road(d)+4.32f*sign,a.height(a.road(d),d)-.05f,d};
            M tr=rz((gen.value()-.5f)*.24f);
            markers.box(base+tr.y*.73f,{.121f,1.59f,.141f},f.cream,tr);
            markers.box(base+tr.y*1.24f,{.14f,.275f,.159f},f.dark,tr);
            markers.box(base+tr.y*1.27f+z*.084f,{.086f,.064f,.01f},f.bolt,tr);
            markers.box(base+tr.y*1.54f,{.158f,.121f,.17f},f.snow,tr);
        }
    }
    for(int i=0;i<368;++i){
        float d=gen.value()*150+22;
        float side=i%2?-1.f:1.f;
        V p{a.road(d)+side*(3.27f+gen.value()*.58f),a.height(a.road(d),d)+.21f,d};
        markers.cone(p-y*.078f,p+V{side*.24f,gen.value()*.32f,.1f},
                     .079f+.176f*gen.value(),.033f,i%4?f.plough:f.drift,5);
    }
    for(int i=0;i<390;++i){
        float v=(i+.7f)/416;
        for(int j:{10,16}){
            V p=pos(float(j)/across,v),q=pos(float(j+1)/across,v);
            p.y+=.017f;q.y+=.017f;
            if(gen.value()<.65f)markers.beam(p-z*.037f,q+z*.049f,.085f,.013f,f.plough,y);
        }
    }
    a.add(markers,parent);
}
void debris(Site& a,U parent){
    Rng r{a.g.seed^7229u};auto& f=a.f;
    for(int k=0;k<9;++k){
        Builder rock("Glacial erratic");
        int n=6+k%3;
        float t=r.value()*tau;
        for(int i=0;i<n;++i){
            auto point=[&](int j,int level){
                float angle=tau*(j%n)/n+t+.147f*level;
                float d=(.77f+.27f*uniform(j%n+U(level)*13u+U(k)*77u))*(level==2?.76f:1.f);
                return ground(angle,d,level==0?-.45f:level==1?.22f:.566f+.24f*uniform(j%n+k*71u));};
            rock.quad(point(i,0),point(i,1),point(i+1,1),point(i+1,0),f.cut);
            rock.quad(point(i,1),point(i,2),point(i+1,2),point(i+1,1),i%3?f.granite:f.stone);
            rock.tri(point(i,2),{.1f,.87f,0},point(i+1,2),i%3?f.drift:f.snow);
        }
        U id=a.mesh(rock);
        for(int i=0;i<76;++i){
            float u=(r.value()-.5f)*379,v=(r.value()-.36f)*271;
            if(std::abs(u)<61&&v<23)continue;
            if(std::abs(u-a.road(v))<5.21f)continue;
            float size=.08f+1.31f*sq(r.value());
            V p{u,a.survey(u,v)-size*.17f,v};
            a.s.objects[a.s.place(id,move(p)*ry(tau*r.value())*scale(V{1,.46f+r.value()*.32f,.6f+r.value()*.51f}*size),parent)].minFootprint=.62f;
        }
    }
}
}
float Site::survey(float u,float v)const{
    // Evaluate the actual supporting triangle, including the diagonal used
    // by geometry::patch. The design surface and its distant mesh can differ
    // by several metres wherever the sampling grid expands.
    if(basin==none)return height(u,v);
    const auto& grid=s.meshes[basin].vertices;
    int stride=resolution+1;
    auto cell=[&](float value,bool across){
        int lo=0,hi=resolution;
        while(hi>lo+1){
            int k=(lo+hi)/2;
            float x0=across?grid[k].p.x:-grid[k*stride].p.z;
            if(x0>value)hi=k;else lo=k;
        }
        return lo;
    };
    int i=cell(u,true),j=cell(-v,false),k=i+j*stride;
    V a=grid[k].p,b=grid[k+1].p,c=grid[k+stride].p,d=grid[k+stride+1].p;
    float w=sat((u-a.x)/(b.x-a.x)),h=sat((v-a.z)/(c.z-a.z));
    if((i+j)%2){
        if(w+h<=1)return a.y+(b.y-a.y)*w+(c.y-a.y)*h;
        return d.y+(c.y-d.y)*(1-w)+(b.y-d.y)*(1-h);
    }
    if(w>=h)return a.y+(b.y-a.y)*w+(d.y-b.y)*h;
    return a.y+(d.y-c.y)*w+(c.y-a.y)*h;
}
void Site::land(){
    U terrain=s.group("Glacial basin",root);
    // Nested resolution without a tile seam. Samples stay dense around the
    // precinct and fans open towards the far hills beyond the tree line.
    int steps=224+g.detail*86;
    auto stretch=[](float t){
        float a=std::abs(t*2-1);
        float b=std::max(0.f,(a-.47f)/.53f);
        return std::copysign(242*a+1895*b*b*b*b,t-.5f);
    };
    auto pos=[&](float i,float j){float u=stretch(i),v=stretch(1-j);return V{u,height(u,v),v};};
    auto mat=[&](float,float){return f.bank;};
    check();resolution=steps;
    basin=s.asset(patch("Basin / winter contour mesh",steps,steps,false,pos,mat));
    s.place(basin,{},terrain);
    serviceRoad(*this,terrain);debris(*this,terrain);
}
}
