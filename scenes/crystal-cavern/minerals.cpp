#include "basin.hpp"

namespace astra::karst {
using geo::Habit;
namespace {
Mesh bloom(U seed,const Minerals& m){
    // Overlapping fan-shaped gills follow cracks in the damp limestone.
    // The underside and luminescent upper skin meet along a rolled rim.
    geo::Sheet out("Shelf mycelium");Rng rng{seed};
    Builder trunk("Reaching stems");
    for(int i=0;i<24;++i){
        float angle=rng.value()*tau;
        V u=around(angle),v=cross(u,up);
        float size=.036f+.19f*sq(rng.value()),reach=.01f+.82f*rng.value();
        V foot=u*reach+V{0,-.075f,0},tip=foot+(u*.39f+up*(.74f+1.3f*rng.value()))*size;
        V mid=mix(foot,tip,.53f)-u*(size*.16f);
        std::array<V,3> stem{foot,mid,tip};
        trunk.sweep(stem,size*.079f,m.hypha,5);
        U start=U(out.mesh.vertices.size());
        for(int r=0;r<=6;++r)for(int k=0;k<=14;++k){
            float a=(k/14.f-.5f)*3.96f,z=r/6.f;
            V dir=u*std::cos(a)+v*std::sin(a);
            float flounce=.084f*std::cos(5*a)+.041f*std::sin(11*a);
            float height=.24f*std::sin(z*2.9f)+z*z*(flounce-.135f);
            out.point(tip+(dir*((.035f+.93f*z)*(1+flounce))+up*height)*size,a,z);
        }
        out.rows(start,15,6,i%4==0?m.cap:m.lichen);
    }
    trunk.append(out.take());return trunk.take();
}
}
void Basin::catalog(){
    auto build=[&](auto make){
        U low=s.asset(make(0));
        U mid=g.detail>0?s.asset(make(1)):low;
        U full=g.detail>1?s.asset(make(2)):mid;
        return Levels{full,mid,low};
    };
    for(int i=0;i<12;++i){
        check();
        U seed=g.seed+17651*i;
        clasts[i]=build([&](int l){
            return geo::breccia("Jointed scree",m.shale,seed,7+l*5,4+l*4);
        });
        float curve=.17f*(uniform(seed)-.5f);
        std::array<geo::Section,9> stem{{{-.073f,1.24f},{.046f,.94f},{.17f,.69f},{.325f,.54f,curve,.02f},
            {.587f,.366f,curve*1.3f,.067f},{.668f,.313f,curve*1.4f,.065f},{.83f,.17f,curve*1.63f,.035f},
            {.962f,.069f,curve*1.88f,.01f},{1,.007f,curve*1.95f,0}}};
        speleothems[i]=build([&](int l){
            return geo::escarpment("Ribbed dripstone",m.travertine,stem,7+l*13,8+l*12,seed,.53f,.18f);
        });
        for(int h=0;h<4;++h){
            geo::Mineral form{Habit(h),m.glass[i%6],m.cleavage,seed+197*h};
            lattice[h][i]=build([&](int l){
                const char* label[]={"Rhombohedral crown","Cleaved selenite","Calcite spar","Needle spray"};
                return form.grow(label[h],l);
            });
        }
    }
    for(U i=0;i<5;++i)colony[i]=s.asset(bloom(g.seed+19*i,m));
}
U Basin::stone(U group,V p,V radii,U seed,U mat,float minimum){
    M tr=move(p)*ry(tau*uniform(seed+63))*rx(.58f*(uniform(seed+28)-.5f))*scale(radii);
    return instance(group,clasts[hash32(seed)%12],tr,solid,mat,minimum,.78f+.39f*uniform(seed+17));
}
void Basin::pendant(U group,V base,V tip,float radius,U seed,U mat,float minimum){
    M tr=basisZ(tip-base,base)*rz(tau*uniform(seed+122))*rx(.5f*pi)*scale({radius,length(tip-base),radius*(.59f+.51f*uniform(seed+76))});
    instance(group,speleothems[hash32(seed)%12],tr,solid,mat,minimum,.65f+.53f*uniform(seed+41));
}
void Basin::habitat(V p,V normal,float span,U seed){
    if(g.detail<1)return;
    M tr=basisZ(normal,p)*rz(uniform(seed)*tau)*rx(pi*.5f)*scale(V(span));
    U id=instance(life,{colony[seed%5]},tr,solid,none,1.05f,.59f+.53f*uniform(seed+28));
    auto& a=s.objects[id];a.pulse=.144f;a.pulseOffset=uniform(seed+36);a.pulseCycles=1+hash32(seed+1)%3;
}
void Basin::nursery(V p,const geo::HeightQuery& bank,U seed){
    // Individual fan caps and branching hyphae on one wet bank. Query
    // each foot separately so the stems follow the folds in the host.
    Rng rng{seed};
    Builder clump("Filaments");
    geo::Sheet caps("Pleated gills");
    int fins=12+g.detail*16,rings=3+g.detail*3;
    for(int i=0;i<44;++i){
        float angle=i*2.399963f+.42f*rng.value();
        float reach=.094f*std::sqrt(float(i));
        V foot=p+around(angle)*reach*V{1.38f,0,1};
        if(!bank.project(foot)||foot.y<.42f)continue;
        float a=angle+.7f*(rng.value()-.5f);
        V front=around(a),side=cross(front,up);
        float size=(.053f+.131f*sq(rng.value()))*(1.1f-.56f*reach);
        float lift=1.14f+.93f*rng.value();
        V tip=foot+(front*.32f+up*lift)*size;
        std::array<V,4> stem{foot-up*(.42f*size),foot+up*(size*.19f),
            mix(foot,tip,.58f)-front*(size*.21f),tip};
        clump.sweep(stem,size*.084f,m.hypha,5+g.detail*3);
        float arc=1.69f+.94f*rng.value(),slant=rng.value()*.38f-.14f;
        U first=U(caps.mesh.vertices.size());
        for(int j=0;j<=2*rings;++j)for(int k=0;k<=fins;++k){
            float yaw=arc*(2.f*k/fins-1.f);
            V dir=front*std::cos(yaw)+side*std::sin(yaw);
            float u=1-std::abs(1-j/float(rings));
            float rim=.089f*std::cos(5*yaw+a)+.047f*std::sin(9*yaw);
            float lamina=.029f*std::cos(23*yaw+.3f*u);
            float height=.174f*std::sin(u*3.2f)+u*u*(rim-.18f)+u*slant*std::cos(yaw);
            height+=j<=rings?.18f*(1-u)+lamina*u*.27f:lamina*u-.037f*(1-u);
            float radius=(.034f+.95f*u)*(1+rim+.61f*lamina);
            caps.point(tip+(dir*radius+up*height)*size,yaw,u);
        }
        caps.rows(first,fins+1,rings,i%5?m.lichen:m.cap);
        caps.rows(first+rings*(fins+1),fins+1,rings,m.lichen);
    }
    if(!caps.mesh.vertices.empty()){
        clump.append(caps.take());
        auto id=add(life,clump.take());
        s.objects[id].minFootprint=.96f;
    }
    // Wet gravel, tiny satellite crystals and a sparse mineral crust.
    for(int i=0;i<93+g.detail*165;++i){
        V foot=p+around(i*2.39996f)*V{1.56f,0,1.27f}*std::sqrt(rng.value());
        if(!bank.project(foot)||foot.y<.05f)continue;
        float r=.012f+.068f*sq(rng.value());
        if(i%27==0&&length(foot-p)>.8f){
            V end=foot+(up+around(float(i))*.49f)*(r*4);
            sprayOf(beach,{foot-up*r,end,r*.46f,Habit::Quartz,1,float(i)},4,seed+i);
        }else{
            U mat=i%9==0?m.travertine:i%4?m.basalt:m.shale;
            stone(beach,foot-up*(r*.23f),{r*1.39f,.74f*r,r},seed+i,mat,.32f);
        }
    }
}
void Basin::crystal(U group,const Formation& f,U seed,float minimum){
    V axis=f.tip-f.foot;U h=U(f.habit);
    int index=f.tint+int(hash32(seed)%2)*6;
    float eccentricity=h==1?.41f:h==2?.73f:.83f+.18f*uniform(seed);
    M tr=basisZ(axis,f.foot)*rz(f.spin)*scale({f.radius,f.radius*eccentricity,length(axis)});
    instance(group,lattice[h][index],tr,mineral,none,minimum,.924f+.093f*uniform(seed+94));
}
void Basin::sprayOf(U group,const Formation& f,int count,U seed,bool fallen){
    Rng rng{seed};
    crystal(group,f,seed);
    V axis=f.tip-f.foot;
    float len=length(axis);
    M basis=basisZ(axis,f.foot);
    for(int i=0;i<count;++i){
        float phase=tau*rng.value();
        V radial=basis.x*std::cos(phase)+basis.y*std::sin(phase);
        bool twin=i<3;
        float h=twin?.49f+.39f*rng.value():.062f+.454f*sq(rng.value());
        float offset=twin?.62f+.47f*rng.value():.88f+2.72f*rng.value();
        V foot=f.foot+radial*(f.radius*offset);
        if(fallen)foot.y=f.foot.y+f.radius*.17f;
        else foot.y=f.foot.y-f.radius*.25f;
        float cant=twin?.025f+.156f*rng.value():.23f+1.31f*rng.value();
        V dir=unit(basis.z+radial*cant);
        if(fallen)dir.y=std::min(-.16f,dir.y);
        else dir.y=std::max(.123f,dir.y);
        Habit habit=twin?f.habit:rng.value()<.3f?Habit::Splinter:f.habit;
        float r=f.radius*(.55f+.57f*rng.value())*h;
        int tint=i%5?f.tint:int(hash32(seed+i)%6);
        float rotation=f.spin+(twin?.38f:3.7f)*rng.value();
        crystal(group,{foot,foot+dir*(len*h),r,habit,tint,rotation},seed+17*i,.49f);
    }
}
void Basin::deposits(U group,V centre,float radius,float height,int count,U seed,int tint){
    Rng rng{seed};
    for(int i=0;i<count;++i){
        float a=i*2.399963f+1.18f*rng.value(),u=std::sqrt(rng.value());
        V dir=around(a),foot=centre+dir*(u*radius);
        float h=height*(1-.49f*u)*(.058f+.95f*sq(rng.value()));
        V tip=foot+unit(dir*(u*1.18f)+up+around(a+1.38f)*(.57f*rng.value()))*h;
        float r=h*(.042f+.16f*rng.value());
        Habit habit=i%3?Habit::Quartz:i%2?Habit::Spar:Habit::Splinter;
        crystal(group,{foot,tip,r,habit,i%4?tint:int(hash32(seed+i)%6),a},seed+i,.45f);
    }
}

void Basin::gardens(){
    using enum Habit;
    // The old growth vault broke along the same direction as the bridge.
    // A paired crown, younger spears and drowned blades share the fault.
    sprayOf(crowns,{{-278,-29,505},{-123,238,451},31,Quartz,0,.58f},24,g.seed+21);
    sprayOf(crowns,{{-242,-19,489},{-271,168,457},19,Blade,1,.88f},15,g.seed+89);
    sprayOf(crowns,{{-287,-15,462},{-89,103,402},17,Blade,5,1.13f},11,g.seed+80);
    sprayOf(crowns,{{-226,-16,514},{-162,109,506},16,Spar,2,.34f},11,g.seed+376);
    deposits(crowns,{-238,-8,499},87,138,105,g.seed+391,1);
    sprayOf(crowns,{{399,-38,168},{321,346,138},48,Quartz,2,1.17f},23,g.seed+119);
    sprayOf(crowns,{{446,-33,64},{557,274,12},34,Blade,1,.32f},19,g.seed+299);
    sprayOf(crowns,{{387,-18,211},{233,168,233},23,Quartz,5,1.29f},26,g.seed+942);
    sprayOf(crowns,{{497,-27,145},{612,135,225},24,Spar,3,1.14f},16,g.seed+152);
    deposits(crowns,{404,-11,163},134,162,160,g.seed+974,0);
    sprayOf(crowns,{{-79,-27,-364},{-16,239,-407},22,Blade,1,1.2f},14,g.seed+317);
    sprayOf(crowns,{{-109,-17,-349},{-202,117,-421},15,Quartz,0,.73f},17,g.seed+333);
    deposits(crowns,{-101,-12,-341},86,134,85,g.seed+102,5);
    // A small, closely spaced ledge rewards looking down from the entry.
    sprayOf(beach,{{114,-4,758},{87,54,752},6,Quartz,2,.41f},18,g.seed+1301);
    sprayOf(beach,{{147,-2,718},{183,87,701},9,Blade,1,.62f},12,g.seed+1391);
    deposits(beach,{129,-3,731},31,51,63,g.seed+27,5);
    // A fractured rib crossing the near shore continues under water,
    // surfacing in three places. The younger tips part the reflections.
    struct Outcrop {V p,tip;float r;int tint;Habit habit;};
    const Outcrop rim[]={
        {{-143,29,691},{-134,54,683},2.93f,4,Spar},
        {{-124,19,723},{-104,37,714},2.75f,0,Quartz},
        {{-107,2,668},{-112,26,648},1.95f,1,Blade},
        {{98,1,535},{142,73,529},8.14f,1,Quartz},
        {{142,-3,416},{117,71,405},8.03f,5,Blade},
        {{157,-3,397},{194,43,408},4.13f,0,Spar},
        {{-342,36,-749},{-204,297,-772},28,5,Quartz},
        {{668,8,-443},{556,231,-408},26,1,Blade}};
    U key=g.seed+189;
    for(auto& rock:rim){
        float r=rock.r;
        V base=rock.p;
        float height=length(rock.tip-base);
        float span=r*4.7f;
        auto ground=support(stone(beach,base-up*(r*1.22f),{span,1.95f*r,span*1.3f},key+102,m.wet,0));
        stone(beach,base-up*78,{span*.76f,91.f,span*.95f},key+103,m.basalt,0);
        sprayOf(crowns,{base-up*r,rock.tip,r,rock.habit,rock.tint,.45f},15,key);
        deposits(crowns,base,span*.61f,height*.53f,41+g.detail*26,key+311,rock.tint);
        Rng chips{key+1843};
        for(int i=0;i<35+g.detail*49;++i){
            float theta=chips.value()*tau;
            float extent=(.082f+.446f*sq(chips.value()))*r;
            V p=base+around(theta)*(span*(.32f+.426f*chips.value()));
            if(!ground.project(p))continue;
            U chip=stone(beach,p-up*(extent*.15f),{extent*1.89f,extent,extent*1.41f},chips.key,i%5?m.limestone:m.chalk);
            if(g.detail>0&&i%13==0&&support(chip).project(p))habitat(p,up,extent*.63f,chips.key);
        }
        key+=819;
    }
    Rng rng{g.seed+1387};
    struct Stand {V p;float length,r;int tint;};
    const Stand forests[]={
        {{1004,14,-359},279,227,1},{{1281,38,131},354,261,0},{{891,16,654},182,269,5},
        {{-987,26,501},242,233,3},{{-1088,12,-637},274,267,1},{{-639,35,-1114},336,224,5},
        {{246,6,-1571},333,190,1},{{-1267,18,1026},218,198,2},{{-2243,-671,-482},308,164,2},
        {{571,7,1465},197,179,3},{{-861,8,1576},312,245,4}};
    for(auto stand:forests){
        check();U seed=rng.key;
        ledge(grove,stand.p-V{0,41,0},{stand.r*1.12f,53,stand.r*1.16f},seed,m.wet);
        for(int i=0;i<46;++i){
            float a=tau*rng.value(),r=std::sqrt(rng.value());
            V base=stand.p+around(a)*(stand.r*r);
            base.y-=29;
            float h=stand.length*(.18f+.858f*sq(rng.value()));
            float pitch=.12f+.97f*rng.value();
            V tip=base+unit(around(a+1.8f)*pitch+up)*h;
            float extent=h*(.042f+.076f*rng.value());
            if(i>=26+g.detail*10)continue;
            Formation mother{base,tip,extent,i%4<2?Blade:Quartz,i%5?stand.tint:0,a};
            if(i%5==0)sprayOf(grove,mother,7,seed+i);
            else crystal(grove,mother,seed+i,.58f);
        }
        deposits(grove,stand.p-V{0,18,0},stand.r,stand.length*.4f,46+g.detail*35,seed+201,stand.tint);
    }
    // Long traversing crystals with both ends lodged in the central karst.
    crystal(grove,{{867,74,105},{1443,344,-276},34,Blade,1,.45f},g.seed+935);
    crystal(grove,{{1250,19,234},{1048,421,-115},26,Blade,5,1.31f},g.seed+1395);
    crystal(grove,{{1103,23,-497},{1179,211,263},24,Blade,0,1.18f},g.seed+525);
}
}
