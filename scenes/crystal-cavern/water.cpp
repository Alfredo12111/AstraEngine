#include "basin.hpp"

namespace astra::karst {
namespace {
struct Cascade {
    V lip,direction;
    float width,speed,level;
    U seed;
    Spill path()const{return {lip,direction*speed,level};}
};
// Perched springs issue from heavily undercut beds. Put the start of
// each reach inside its headwall. The arch and the rising channel banks
// conceal the source at oblique angles as well as in plan.
void resurgence(Basin& b,const Cascade& fall,float reach){
    V along=unit(fall.direction),side=cross(up,along);
    V start=fall.lip-along*reach+up*4.1f;
    float r=fall.width;
    Rng rng{fall.seed+271};auto& m=b.m;
    V toe=start-along*(r*.49f);
    float h=.68f*r;
    V size{1.37f*r,1.36f*h,.73f*r};
    if(std::abs(along.x)>.8f)std::swap(size.x,size.z);
    b.ledge(b.delta,toe-up*(h*.95f),size,fall.seed+1039,m.basalt,2);
    b.ledge(b.delta,toe-up*(h*2.86f),size,fall.seed+1049,m.shale,1);
    V a=start+along*(r*.46f);
    b.bridge(b.delta,a-side*(.77f*r),a+side*(.84f*r)+along*(.14f*r),r*.46f,r*.32f,r*.12f,fall.seed+18);
    for(int j:{-1,1}){
        V rim=a+side*(r*(j<0?-.753f:.847f));
        b.stone(b.delta,rim-up*(.28f*r),{.31f*r,.62f*r,.339f*r},fall.seed+603+j,m.wet);
        V axis=up*.76f+along*.38f+side*(.31f*j);
        V base=rim+up*(.13f*r);
        b.sprayOf(b.delta,{base,base+axis*(r*(j<0?.77f:.48f)),.065f*r,geo::Habit::Blade,j<0?0:3,.39f},9,fall.seed+821+j);
    }
    for(int k=0;k<48+24*b.g.detail;++k){
        float u=.96f*rng.value(),lane=(k%2?-1.f:1.f)*(.51f+.23f*rng.value());
        float bend=.21f*(1-u)*std::sin(u*7);
        V p=start+along*(u*reach)+side*(r*(lane+bend))-up*(4.1f*u);
        float rad=r*(.009f+.131f*sq(rng.value()));
        b.stone(b.delta,p-up*(rad*.13f),{rad*1.33f,rad*.97f,rad},rng.key,k%7?m.wet:m.travertine);
    }
    // Midstream drumlins split the swiftest race. A low lee ridge
    // trails each wedge back towards the outlet.
    for(int j=0;j<4;++j){
        float u=.27f+j*.154f,lateral=.31f*std::sin(j*2.47f+.68f);
        float rill=r*(.063f+.033f*rng.value()-.009f*j);
        V p=start+along*(reach*u)+side*(lateral*r)-up*(4.1f*u);
        for(int i=0;i<7;++i){
            float sizeR=rill*(1-i*.117f);
            V island=p+along*(rill*.51f*i)+side*(.39f*rill*std::sin(float(i)));
            b.stone(b.delta,island-up*(sizeR*.49f),{sizeR,sizeR*.913f,sizeR*.86f},fall.seed+31*j+i,m.basalt);
        }
    }
}
// Several displaced and partially separated skins, each with a local time
// of flight. Narrow strands peel off the sides as the curtain accelerates.
void curtains(Basin& b,const Cascade& fall,int index){
    auto& m=b.m;Rng rng{fall.seed};
    V dir=unit(fall.direction),right=unit(cross(up,dir));
    auto centre=fall.path();
    float wide=fall.width,duration=centre.flight(),drop=fall.lip.y-fall.level;
    if(index>=0)b.s.waterways.impacts[index]={centre.impact(),std::max(14.f,wide*.69f)};
    // The last channel edge, the airborne inlet and the threshold
    // underneath it share the same worn lip across the full span.
    auto lip=[&](float lane){
        float notch=.018f*std::sin(23.6f*lane)+.049f*std::cos(lane*11.2f+float(index));
        float rill=geo::noise({lane*17,4,7},fall.seed);
        return fall.lip+right*(lane*wide)+dir*(wide*(notch+.018f*rill))
              +up*(wide*(.007f*rill+.003f*std::sin(lane*29.3f)));
    };
    geo::Sheet sheets("Braided fall"),offshoots("Breaking water");
    int layers=10+int(std::sqrt(wide)*1.41f)+b.g.detail*8;
    for(int l=0;l<layers;++l){
        bool outer=l>=4;
        int across=outer?3+b.g.detail*2:21+12*b.g.detail;
        int steps=outer?19+b.g.detail*8:29+b.g.detail*18;
        float sweep=outer?.007f+.075f*sq(rng.value()):.17f+.123f*rng.value();
        float middle=outer?rng.value()-.5f:(l-1.5f)*.24f;
        // The stream bed is divided by uneven rock teeth. At the brink,
        // different heads and speeds stretch the airborne sheets apart.
        float kSpeed=outer?.54f+.731f*rng.value():.771f+.341f*rng.value();
        float phase=tau*rng.value();
        float drift=outer?.311f*(rng.value()-.5f):.043f*(l-2);
        float breakAt=outer&&l%4==0?.63f+.31f*rng.value():1;
        auto& sheet=outer?offshoots:sheets;
        U start=U(sheet.mesh.vertices.size());
        for(int j=0;j<=steps;++j)for(int i=0;i<across;++i){
            float x=float(i)/(across-1)-.5f;
            float lane=middle+sweep*x;
            float ratio=float(j)/steps*breakAt;
            float t=duration*ratio;
            if(breakAt<1)t+=duration*ratio*ratio*ratio*.06f*std::sin(x*9.1f+phase);
            float flux=std::sin(lane*23+phase)+.42f*std::sin(lane*67+phase*2.1f)+.25f*std::sin(lane*134);
            float spread=1-.31f*std::sin(pi*ratio)+.801f*ratio*ratio;
            float tear=std::sin(phase+ratio*12)*.039f+std::sin(phase+ratio*5.6f)*.046f;
            float curl=geo::noise({lane*9,ratio*17,phase},fall.seed+12);
            float wind=ratio*ratio*(.089f+.061f*std::sin(ratio*7+phase));
            float lateral=wide*(drift*ratio+x*sweep*(spread-1)+wind+ratio*(tear+.078f*curl));
            Spill branch=centre;
            branch.source=lip(lane);
            branch.velocity*=kSpeed+.066f*flux;
            V p=branch.position(t)+right*lateral;
            float crimp=geo::noise({lane*19,ratio*9,phase},fall.seed);
            float reach=(.016f*flux+.084f*ratio*crimp)*wide;
            p+=dir*(ratio*reach);
            p.y-=ratio*ratio*(branch.source.y-fall.lip.y);
            if(j==steps&&breakAt==1)p.y-=1.34f;
            sheet.point(p,lane*wide+phase,t);
        }
        sheet.rows(start,across,steps,outer?(l%4==0?m.foam:m.mist):(l%3==0?m.jet:m.rain));
    }
    b.add(b.water,sheets.take(),veil);b.add(b.water,offshoots.take(),spray);
    // Whitewater tongues arc away from the impact. The material advects
    // foam from the centre and breaks the tips into droplets.
    geo::Sheet plume("Plunge pool jets");
    for(int j=0;j<30+b.g.detail*36;++j){
        float x=(rng.value()-.5f)*wide;
        V foot=centre.impact()+right*x+dir*(wide*.21f*rng.value());
        float a=(rng.value()-.5f)*pi;
        float speed=std::sqrt(19.62f*std::min(.15f*drop,.32f*wide))*(.19f+.76f*rng.value());
        V axis=dir*std::cos(a)+right*std::sin(a);
        Spill arc{foot+up*.018f,(axis*(.23f+.66f*rng.value())+up)*speed,fall.level};
        float durationJet=arc.flight();
        U base=U(plume.mesh.vertices.size());
        float startR=(.007f+.039f*rng.value())*wide;
        for(int k=0;k<=12;++k){
            float u=k/12.f,t=u*durationJet;
            V p=arc.position(t);
            float r=startR*(1-.951f*u);
            plume.point(p-right*r,x-r,t);plume.point(p+right*r,x+r,t);
        }
        plume.rows(base,2,12,j%3?m.mist:m.foam);
    }
    b.add(b.water,plume.take(),spray);
    // The source can be either a broad race or a side weir crossing the
    // next terrace. Its along-stream coordinate is continuous at the lip.
    geo::Sheet race("Supply channel");
    float reach=std::clamp(wide*2,49.f,247.f);
    geo::Sheet shelf("Fluted spillway");
    bool spring=index>=0&&index<8&&index!=2&&index!=6;
    if(spring)resurgence(b,fall,reach);
    int across=31+12*b.g.detail,spans=23+6*b.g.detail;
    if(spring){across+=12*b.g.detail;spans*=2;}
    for(int j=0;j<=spans;++j)for(int i=0;i<=across;++i){
        float u=float(j)/spans,x=float(i)/across-.5f;
        float d=(u-1)*reach;
        float lane=x*(1.26f-.12f*u);
        if(spring)lane*=1-.31f*std::sin(u*pi)*(.43f+.57f*std::sin(8*u+.45f));
        float bend=(1-u)*.21f*std::sin(u*7);
        V p=lip(lane)+dir*d+right*(bend*wide);
        p.y+=(1-u)*(4.1f+.24f*std::sin(23*x+u*9));
        float wave=geo::relief({9*lane,u*21,5},fall.seed+78);
        p.y+=std::min(wide*.0041f,.6f)*wave*std::min(1.f,-d*.17f);
        race.point(p,lane*wide,d/fall.speed);
        float fluting=geo::noise({13*lane,2*u,2},fall.seed);
        float edge=sat((std::abs(x)-.353f)*8.4f);
        float bank=spring?.059f+.14f*sq(1-u):.081f;
        float rise=sq(edge)*(bank+.077f*fluting)+.028f*fluting-.025f;
        shelf.point(p+up*(rise*wide));
    }
    race.rows(0,across+1,spans,m.river);
    b.add(b.water,race.take(),veil);
    // Undercut rimstone merging into the ledge. The channel has a
    // supporting bed in side views and fully modelled weathered teeth.
    for(int j=1;j<=17;++j)for(int i=0;i<=across;++i){
        float x=float(i)/across-.5f,u=j/17.f;
        V p=shelf.mesh.vertices[spans*(across+1)+i].p;
        float fold=geo::noise({x*16,u*7,3},fall.seed);
        float rib=geo::noise({x*32,u*2,6},fall.seed);
        float recess=.024f+.41f*u-.052f*std::sin(u*19)-.113f*fold-.058f*rib;
        p-=dir*(wide*recess*std::min(1.f,6.f*u))+up*(u*std::min(drop,.94f*wide+9));
        p+=right*(wide*u*(.13f*x+.027f*fold));
        shelf.point(p);
    }
    shelf.rows(0,across+1,spans+17,m.wet);
    b.add(b.delta,shelf.take());
    for(int k=0;k<26;++k){
        float u=(k%13)/13.f;
        float r=wide*(.051f+.136f*rng.value());
        V p=fall.lip-dir*((1-u)*reach)+right*(wide*((k%2?1.f:-1.f)*.61f+.21f*(1-u)*std::sin(7*u)));
        p.y-=.16f*r;
        b.stone(b.delta,p,{r*1.45f,r*.84f,r},rng.key,m.wet);
    }
}
}
void Basin::seep(){
    // A human-scale pool under the western shelf. Its roots continue
    // down into the limestone bench rather than ending at the waterline.
    Size first=s.objects.size();
    U key=g.seed+28971;
    std::array<geo::Section,9> trunk{{{-251,37},{-174,29},{-94,24},{-61,31},{-8,20},
        {9,19},{28,23},{77,17},{93,6}}};
    add(reefs,geo::escarpment("Root of the spring",m.wet,trunk,59,131,key,.71f,.16f),
        solid,move({-341,0,327}));
    ledge(reefs,{-330,17,316},{21,34,28},key+1,m.shale,2);
    U canopy=ledge(roof,{-308,19,313},{29,5,15},key+2,m.limestone,2);
    bridge(reefs,{-325,13,319},{-292,14,305},6,7,4,key+13);
    auto ceiling=support(canopy);
    Rng rand{key+19};
    for(int i=0;i<81+g.detail*53;++i){
        V p={-318+38*rand.value(),18,299+29*rand.value()};
        if(!ceiling.project(p,true))continue;
        float r=.17f+.74f*rand.value();
        pendant(roof,p+up*r,p-up*(1+6*sq(rand.value())),r,key+i,i%5?m.wet:m.chalk);
    }
    std::array<V,4> centres{{{-305,.95f,311},{-298,.79f,302},{-287,1.16f,306},{-283,.82f,318}}};
    int n=0;
    for(auto p:centres){
        U seed=key+101*(++n);
        // Root the terrace in the lake bed. Model in metres to keep
        // weathering at the top small even on a 200 m submerged pier.
        float rootY=bedHeight(p.x,p.z)-27;
        std::array<geo::Section,7> post{{{rootY,13},{.76f*rootY,8},{.27f*rootY,7.3f},
            {-11,4.7f},{-6,6.3f},{-3,5.8f},{-1.5f,5.2f}}};
        auto pier=geo::escarpment("Drowned column",m.wet,post,18+g.detail*10,42,seed+3,.68f,.13f);
        add(beach,std::move(pier),solid,move(p));
        auto rim=support(ledge(beach,p-up*2.13f,{6.8f,2.1f,5.2f},seed,m.wet,2));
        for(int j=0;j<34+g.detail*32;++j){
            float a=tau*rand.value();
            V base=p+around(a)*V{6.8f,0,5.2f}*(.21f+.86f*rand.value());
            if(!rim.project(base)||base.y<-.53f)continue;
            U chipSeed=rand.key;
            float size=.097f+.47f*sq(rand.value());
            U chip=stone(beach,base,{size*1.7f,size*.73f,size*1.12f},chipSeed,j%4?m.wet:m.chalk);
            if(j%7==0&&support(chip).project(base))
                habitat(base,up,.67f*size,chipSeed);
            if(j%13==0){
                V tip=base+up*(size*6.41f)+around(a)*size*1.9f;
                sprayOf(beach,{base,tip,.421f*size,geo::Habit::Spar,(n+j)%6,a},12,chipSeed);
            }
        }
        deposits(beach,p-up*.37f,2.12f,3.9f,73,seed+848,n%2?2:1);
    }
    // A boulder dipping into the pool carries a small shelf colony.
    V pillow{-299.91f,.37f,312.58f};
    U bank=stone(beach,pillow,{1.68f,.81f,1.24f},key+877,m.wet,0);
    s.objects[bank].medium=s.objects[bank].coarse=none;
    nursery(pillow,support(bank),key+419);
    // Trace the vertical channel through the actual nearby rock meshes.
    // Built-in and custom seeds can have different scree, ledges and caps.
    std::vector<geo::HeightQuery> obstacles;
    for(Size i=first;i<s.objects.size();++i){
        auto& o=s.objects[i];auto& mesh=s.meshes[o.mesh];
        auto box=mesh.bounds.transformed(o.local);
        if(box.hi.y<0||box.lo.y>7||box.hi.x<-302||box.lo.x>-288||box.hi.z<306||box.lo.z>321)continue;
        obstacles.emplace_back(mesh,o.local);
    }
    auto open=[&](V p){
        for(auto& obstacle:obstacles){
            V q=p;
            if(obstacle.project(q)&&q.y>-.15f&&obstacle.project(q,true)&&q.y<p.y+.06f)return false;
        }
        for(auto v:s.waterways.springs)if(v.w>0&&sq(v.xyz.x-p.x)+sq(v.xyz.z-p.z)<2.25f)return false;
        return true;
    };
    F4 sources[]={{-298,3.58f,315,1.677f},{-295,5.24f,310,1.149f},
                  {-297.81f,3.94f,312.45f,2.163f},{-291,6.33f,316,2.821f}};
    for(int i=0;i<4;++i){
        auto v=sources[i];U seed=key+1771*i;
        for(int j=0;j<80;++j){
            V drop=v.xyz+around(j*2.39996f)*(.49f*std::sqrt(float(j)));
            V p=drop;
            if(!ceiling.project(p,true)||p.y<drop.y+1||!open(drop))continue;
            pendant(roof,p+up*.51f,drop,1.23f,seed,m.travertine,0);
            auto& o=s.objects.back();
            // Use this exact apex across LOD transitions.
            o.medium=o.coarse=none;
            V tip=p;
            for(auto& vertex:s.meshes[o.mesh].vertices){
                auto q=o.local.point(vertex.p);
                if(q.y<tip.y)tip=q;
            }
            if(!open(tip)){s.objects.pop_back();continue;}
            s.waterways.springs[i]={tip,v.w};
            break;
        }
    }
}
void Basin::cataracts(){
    auto reservoir=[&](V a,V b,const char* label){
        geo::Sheet mesh(label);
        // Small tiles bound the BVH. The displaced interface is refined
        // by the tracer at the ray, independently of grid tessellation.
        for(int j=0;j<=21;++j)for(int i=0;i<=28;++i)
            mesh.point({mix(a.x,b.x,i/28.f),a.y,mix(b.z,a.z,j/21.f)});
        mesh.rows(0,29,21,m.lake);
        add(water,mesh.take(),pool);
    };
    auto& w=s.waterways;
    reservoir({w.bounds.xyz.x,w.level,w.bounds.xyz.z},{w.bounds.xyz.y,w.level,w.bounds.w},"Cenote");
    reservoir({-5650,w.lower,-2902},{-1400,w.lower,2250},"Outflow sump");
    // Water crosses a series of travertine shelves. Lips overhang the
    // irregular downstream profile so the entire parabolic fall is clear.
    struct Reach {V lip;float width,speed,level;V dir;float depth;};
    const Reach reaches[]={
        {{226,524,-984},136,13.6f,0,{0,0,1},224},
        {{23,351,-1034},78,12.5f,139,{0,0,1},178},
        {{12,139,-898},104,8.8f,0,{0,0,1},143},
        {{562,302,-780},68,10.4f,0,{0,0,1},185},
        {{-835,243,-288},104,11.3f,0,{.6f,0,.8f},145},
        {{1482,368,402},117,13.8f,0,{-1,0,0},214},
        {{-1524,0,-373},131,14.6f,-668,{-1,0,0},148},
        {{-2240,305,-951},92,17.3f,-668,{0,0,1},176}
    };
    int index=0;
    for(auto& f:reaches){
        check();
        U seed=g.seed+3139*index;
        V pier=f.lip-f.dir*(f.depth*1.006f);
        float height=(f.lip.y+195)*.5f;
        if(index==7)height=607;
        if(index!=6){
            V shape{std::max(137.f,f.width*1.142f),height,f.depth};
            if(f.dir.x==-1)std::swap(shape.x,shape.z);
            ledge(delta,pier-up*(height+7),shape,seed,m.shale,3);
            for(int j=0;j<4;++j){
                float k=float(j)/4;
                V p=pier-up*(2*height*(.218f+.21f*j));
                V r{shape.x*(1.09f+.12f*std::sin(7*k)),.089f*height,shape.z*.947f};
                ledge(delta,p,r,seed+j+104,j%2?m.travertine:m.basalt,1);
            }
            for(int j=0;j<2;++j){
                V right=unit(cross(up,f.dir));
                V side=pier+right*(shape.x*(j?.92f:-.92f));
                float h=shape.x*(.589f+.27f*j);
                sprayOf(delta,{side-up*23,side+up*h+right*(h*(j?.61f:-.43f)),.16f*h,geo::Habit::Spar,j?1:3,.46f},8,seed+611*j);
            }
        }
        curtains(*this,{f.lip,f.dir,f.width,f.speed,f.level,seed},index);
        if(index==0){
            // A fault-fed spring, visible when flying up through the arch.
            // Twin slots drain across adjacent ledges into the headrace.
            ledge(delta,{218,552,-1245},{104,38,51},seed+371,m.basalt,2);
            stone(delta,{177,537,-1193},{19,24,21},seed+390,m.wet);
            stone(delta,{230,543,-1200},{19,28,24},seed+394,m.wet);
            stone(delta,{268,540,-1193},{28,31,23},seed+395,m.shale);
            curtains(*this,{{205,551,-1183},{0,0,1},35,7,526,seed+392},-1);
            curtains(*this,{{246,558,-1186},{0,0,1},13,5.3f,526,seed+396},-1);
            for(int i=0;i<59;++i){
                V foot{173+94*uniform(seed+813+i),526,-1171+14*uniform(seed+301+i)};
                float r=.31f+3.61f*sq(uniform(seed+176+i));
                stone(delta,foot,{r*1.19f,r,r*.84f},seed+i+211,m.wet);
                if(i%6==1)crystal(delta,{foot-up*r,foot+V{r,3.76f*r,1.39f*r},r*.51f,geo::Habit::Quartz,1,.74f},seed+i);
            }
            // The eastern part of the fall strikes this ledge, breaking
            // the descending wall in two. Feed the lower veil from here.
            V pierFoot{323,37,-958};
            ledge(delta,pierFoot,{96,194,157},seed+2801,m.wet,2);
            ledge(delta,{337,231,-924},{103,23,127},seed+2810,m.travertine,2);
            curtains(*this,{{328,254,-803},{0,0,1},79,10,0,seed+2818},8);
            curtains(*this,{{394,249,-807},{0,0,1},18,8.7f,0,seed+2828},9);
        }
        if(index==0||index==4||index==5||index==7){
            V right=unit(cross(up,f.dir));
            for(int k=0;k<3;++k){
                V lip=f.lip+right*((k==2?-1.f:1.f)*(.615f+.152f*k)*f.width)-up*(5.f+k*5);
                curtains(*this,{lip,f.dir,f.width*(.074f+.033f*k),f.speed*(.71f+.087f*k),f.level,seed+177*(k+1)},-1);
            }
        }
        ++index;
    }
}
}
