#include "basin.hpp"

namespace astra::karst {
U Basin::ledge(U group,V centre,V radii,U seed,U material,int density){
    // A sequence of harder beds over softer scalloped bedding. The final
    // radius becomes a nearly planar, gently tilted cap for the next layer.
    std::array<geo::Section,14> p{{{-1,.61f},{-.82f,1.055f},{-.58f,.83f},{-.37f,.89f},
        {-.21f,.73f},{-.036f,1},{.041f,1.039f},{.14f,.94f},{.47f,.988f},{.66f,.88f},
        {.84f,1.061f},{.95f,1},{1,.71f},{1.022f,.13f}}};
    float a=.38f*uniform(seed+86)-.19f;
    M local=move(centre)*ry(a)*scale(radii);
    auto build=[&](int l){
        int steps=l==0?2:l==1?4:7;
        int sides=(4+density*3)*steps,spans=13*steps;
        return s.asset(geo::escarpment("Laminated terrace",material,p,sides,spans,seed,.56f,.092f));
    };
    U low=build(0),mid=g.detail?build(1):low,high=g.detail>1?build(2):mid;
    U id=instance(group,{high,mid,low},local);
    Rng rng{seed};
    for(int i=0;i<density*14+9;++i){
        float angle=tau*rng.value();
        V n=around(angle);
        V base=local.point(n*(.73f+.23f*rng.value())+up*(.74f+.146f*rng.value()));
        float h=(.093f+.7f*sq(rng.value()))*radii.y;
        float size=std::min(.14f*radii.x,h*(.13f+.33f*rng.value()));
        pendant(group,base,base-up*h,size,seed+81*i,i%4?material:m.travertine);
        if(g.detail>0&&i%3==0){
            float r=size*(.86f+.29f*rng.value());
            stone(group,local.point(n*.75f+up*.96f),{r*2,r*.71f,r},seed+91*i,material);
        }
    }
    return id;
}
void Basin::bridge(U group,V a,V b,float rise,float width,float depth,U seed){
    V span=b-a,side=unit(cross(span,up));
    auto rib=[&](float t){
        float u=4*t*(1-t);
        return mix(a,b,t)+up*(rise*u)+side*(width*(.38f*std::sin(4*t)+.16f*std::sin(11*t)));
    };
    auto section=[&](float t,float angle){
        float c=std::cos(angle),sine=std::sin(angle);
        float h=std::pow(std::abs(2*t-1),2.8f);
        V p=rib(t)+side*(width*c)+up*(depth*sine);
        float fault=geo::relief(p*(1.71f/width),seed);
        float delam=geo::noise({.29f*c,t*8.f,.1f*geo::strata(p)},seed+171);
        return rib(t)+side*(width*c*(1+.24f*fault+.12f*delam+.8f*h))+
            up*(depth*(sine*(1+.17f*fault+2.75f*h)+.41f*fault+.08f*delam-.78f*h));
    };
    geo::Sheet mesh("Vadose arch");
    int nu=84+56*g.detail,nv=32+21*g.detail;
    for(int i=0;i<=nu;++i)for(int j=0;j<nv;++j)mesh.point(section(float(i)/nu,tau*j/nv));
    mesh.rows(0,nv,nu,m.limestone,true);
    add(group,mesh.take());
    Rng rng{seed+718};
    for(int i=0;i<66+g.detail*72;++i){
        float f=rng.value();
        float angle=rng.value()*2.46f+3.46f;
        V base=section(f,angle)+up*depth*.061f;
        float h=depth*(.077f+1.236f*sq(rng.value()));
        float r=h*(.118f+.146f*rng.value());
        U key=rng.key;
        if(i%17==0)
            sprayOf(group,{base,base-up*(h*1.57f)+side*r,r*.84f,geo::Habit::Blade,1,angle},3,key,true);
        else pendant(group,base,base-up*h,r,key,i%4?m.shale:m.travertine);
        if(i%2==0){
            V high=section(f,pi*.28f+1.62f*rng.value())-up*.08f*depth;
            stone(group,high,{r*2,r,r*1.38f},key+71,m.basalt);
        }
    }
}
void Basin::cathedrals(){
    // Buttresses carry the vault. Eroded necks divide the lake into
    // overlapping sightlines with passages between them.
    struct Pier {V base;float top,radius;V lean;};
    const Pier piers[]={
        {{-1092,-263,-416},1380,315,{-78,0,56}},{{-254,-227,-773},1310,122,{-154,0,-41}},
        {{803,-207,-570},1490,248,{172,0,121}},{{1613,-227,-664},1580,236,{38,0,88}},
        {{-1398,-277,976},1370,372,{-211,0,-38}},{{1292,-221,1123},1340,281,{222,0,-99}},
        {{-700,-203,713},1220,193,{-68,0,69}},{{732,-204,634},1310,195,{52,0,57}},
        {{-614,-233,-1807},1480,346,{-25,0,72}},{{620,-168,-2056},1367,231,{97,0,-32}},
        {{-2220,-916,-1063},1160,302,{192,0,-37}},{{-2581,-984,313},965,226,{-28,0,72}},
        {{-3184,-937,34},761,346,{129,0,-136}},{{-1612,-822,641},1077,182,{-58,0,86}}
    };
    U i=0;
    for(auto pier:piers){
        check();U seed=g.seed+1777*i;
        float h=pier.top-pier.base.y,r=pier.radius;
        std::array<geo::Section,17> p{{{0,1.83f},{.09f,1.18f},{.126f,.91f},{.21f,.82f},{.245f,.91f},
            {.32f,.61f},{.38f,.64f},{.46f,.74f},{.49f,.691f},{.53f,.74f},{.61f,.87f},{.651f,.791f},
            {.68f,.894f},{.74f,1.15f},{.82f,1.731f},{.92f,2.45f},{1,2.19f}}};
        for(auto& section:p){
            section.shiftX=section.height*pier.lean.x/r+.16f*geo::noise({section.height*3,4,9},seed);
            section.shiftZ=section.height*pier.lean.z/r+.2f*geo::noise({4,7,section.height*3},seed);
        }
        int sides=32+29*g.detail;
        add(reefs,geo::escarpment("Undercut buttress",i%3?m.shale:m.basalt,p,sides,48+48*g.detail,seed,.81f,.198f),
            solid,move(pier.base)*scale({r,h,r*.91f}));
        Rng rng{seed};
        for(int j=0;j<51+g.detail*32;++j){
            V n=around(tau*rng.value());
            bool hanging=j%3!=0;
            float k=hanging?.818f:.113f;
            V base=pier.base+(pier.lean+up*h)*k+n*(r*(.68f+.61f*rng.value()));
            float length=h*(.129f+.311f*sq(rng.value()));
            V tip=base+(hanging?-up:up)*length+n*(length*.053f);
            float width=r*(.05f+.24f*rng.value());
            pendant(reefs,base,tip,width,seed+j,j%3?m.limestone:m.shale);
        }
        ++i;
    }
    bridge(dolines,{-1174,242,-397},{-269,287,-771},172,106,57,g.seed+163);
    bridge(dolines,{-309,537,-801},{833,457,-624},144,123,62,g.seed+235);
    bridge(dolines,{796,278,-591},{1591,312,-663},193,105,56,g.seed+421);
    bridge(dolines,{-2671,47,381},{-1494,103,-277},121,84,34,g.seed+515);
    bridge(dolines,{-2210,-413,-1015},{-2562,-317,329},146,146,69,g.seed+301);
    bridge(dolines,{-1144,484,-396},{-719,392,693},121,107,64,g.seed+366);
    // A close overhang occludes the top of the entry, then gives way to
    // the far, much higher roof as the camera leaves the beach.
    U west=ledge(roof,{-469,413,592},{368,177,264},g.seed+234,m.basalt,3);
    U east=ledge(roof,{555,419,481},{293,171,281},g.seed+991,m.shale,3);
    // The two close benches are part of the roof and the columns,
    // with a fracture line between the edge and the high tympanum.
    bridge(roof,{-694,495,687},{-278,541,626},94,135,89,g.seed+799);
    bridge(roof,{478,539,470},{764,513,601},63,183,96,g.seed+879);
    auto left=support(west),rightBank=support(east);
    Rng rng{g.seed+88};
    for(int j=0;j<189;++j){
        bool right=j%3==0;
        V start=right?V{527,318,482}:V{-421,305,598};
        V base=start+V{(rng.value()-.5f)*433,24*rng.value(),(rng.value()-.5f)*286};
        float h=43+173*sq(rng.value()),r=h*(.056f+.176f*rng.value());
        auto& rock=right?rightBank:left;
        if(!rock.project(base,true))continue;
        base.y+=.59f*r;
        V tip=base-up*h;
        if(j%16==0)sprayOf(roof,{base,tip,r*.54f,geo::Habit::Blade,3,.65f},5,rng.key,true);
        else pendant(roof,base,tip,r,rng.key,j%5?m.basalt:m.limestone);
    }
    // Dense, scalloped curtains of calcite follow the actual overhang,
    // including the return underneath its lip seen from the higher paths.
    for(int side=0;side<2;++side){
        auto& rock=side?rightBank:left;
        auto tr=s.objects[side?east:west].local;
        for(int j=0;j<197+138*g.detail;++j){
            float angle=tau*rng.value();
            V p=tr.point(around(angle)*(.64f+.46f*rng.value()));
            if(!rock.project(p,true))continue;
            float column=geo::relief(p*.018f,g.seed+1987);
            float length=(9.f+114.f*sq(rng.value()))*std::clamp(.72f+column,.31f,1.27f);
            float width=length*(.079f+.24f*rng.value());
            U key=rng.key;
            pendant(roof,p+up*width,p-up*length,width,key,j%8?m.shale:m.travertine);
            if(j%4==0)stone(roof,p,{1.38f*width,width,.97f*width},key+77,m.limestone);
        }
    }
}
void Basin::terraces(){
    const V islands[][2]={
        {{-277,-24,491},{127,43,89}},{{414,-23,152},{166,46,134}},{{-124,-38,-363},{131,52,88}},
        {{142,-18,742},{63,34,58}},{{242,-37,774},{121,86,167}},{{-358,-63,644},{153,124,199}},
        {{-198,-62,833},{148,99,164}},{{-84,-95,1022},{175,112,99}},{{182,-61,994},{189,134,112}},
        {{-333,28,-834},{178,201,208}},{{-979,-42,-481},{317,156,394}},{{971,-61,-788},{291,249,318}},
        {{-1269,49,-151},{215,173,132}},{{-1127,-18,1011},{233,119,215}},{{991,33,1088},{271,208,333}},
        {{302,39,-1551},{406,169,299}},{{-853,128,-1339},{478,189,465}}};
    Rng rng{g.seed+16};
    for(auto& pair:islands){
        V p=pair[0],r=pair[1];U seed=rng.key;
        auto surface=support(ledge(beach,p,r,seed,m.basalt,2));
        // The shelf grows out of submerged bedrock.
        if(p.y-r.y>-159)stone(beach,{p.x,-128,p.z},{r.x*.78f,142,r.z*.77f},seed+103,m.wet,0);
        for(int i=0;i<172;++i){
            float a=tau*rng.value();
            V base=p+around(a)*r*(.58f+.58f*rng.value());
            float size=(.012f+.174f*sq(rng.value()))*std::min(r.x,r.z);
            if(i>=46+63*g.detail)continue;
            if(!surface.project(base))continue;
            base.y-=.16f*size;
            U chip=stone(beach,base,{size*1.47f,size*.92f,size},rng.key,i%7?m.shale:m.limestone);
            if(g.detail>0&&i%11==0&&size>1&&base.y<29&&base.y>-size&&support(chip).project(base))
                habitat(base,up,size*.49f,rng.key);
        }
    }
}
}
