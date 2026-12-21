#include "basin.hpp"

namespace astra::karst {
namespace {
struct Chamber {
    V c,r;
    // Positive in air. Outside the blend collar the cheaper quadratic
    // suffices to reject distant passages.
    float sample(V p)const{
        V d=p-c;
        if(std::abs(d.x)>r.x+270||std::abs(d.z)>r.z+270||std::abs(d.y)>r.y+270)return -350;
        d={d.x/r.x,d.y/r.y,d.z/r.z};
        return (1-length(d))*std::min({r.x,r.y,r.z});
    }
};
float join(float a,float b,float fillet){
    float overlap=std::max(0.f,fillet-std::abs(a-b));
    return std::max(a,b)+.25f*overlap*overlap/fillet;
}
}
void Basin::shell(){
    // Coalesced solution cavities. The downstream conduit is a separate
    // elevation, connected through a collapse trench in the west wall.
    const Chamber voids[]={
        {{87,423,-38},{3040,881,2950}},{{-2487,235,-982},{1327,850,1132}},
        {{-2140,-147,-240},{959,1157,1914}},{{-2733,-576,831},{2080,473,774}},
        {{-4420,-499,1247},{1323,501,1031}},{{-5536,-371,1725},{1190,362,780}},
        {{-3455,163,-1714},{1765,585,909}},{{-4759,299,-1470},{1534,473,658}},
        {{-234,421,-2730},{1339,843,1823}},{{637,398,-4115},{1362,633,932}},
        {{2076,248,-3890},{1168,405,584}},{{2307,511,-730},{1688,914,1351}},
        {{3816,659,-1242},{1707,631,878}},{{5086,881,-989},{1521,563,977}},
        {{5841,713,75},{866,561,1549}},{{1406,178,2083},{1094,603,1668}},
        {{2457,107,3161},{1664,463,849}},{{-547,373,2216},{2134,621,935}},
        {{-1827,321,2901},{877,612,906}},{{-2830,630,3258},{1264,634,728}}
    };
    V sun=-s.lights.front().direction;
    auto field=[&](V p){
        V w=p+V{88*geo::noise(p*.0027f,g.seed+88),61*geo::noise(p*.0039f,g.seed+930),94*geo::noise(p*.0033f,g.seed+26)};
        float air=-450;
        for(auto& cell:voids)air=join(air,cell.sample(w),146);
        if(p.y>100){
            for(auto hole:s.waterways.openings){
                V off=p-hole.xyz;
                V q=off-sun*dot(off,sun);
                float width=hole.w*(.92f+.14f*std::sin(.0054f*p.y));
                float r2=len2(q);
                if(r2<sq(width+330))
                    air=join(air,width-std::sqrt(r2)+22*geo::noise(p*.0091f,g.seed+43),95);
            }
        }
        return air;
    };
    auto warp=[&](V p){
        V q=p*.0041f;
        V shear{geo::relief(q,g.seed),geo::relief(q+V{37,9,2},g.seed),geo::relief(q+V{17,-31,21},g.seed)};
        float layer=geo::strata(p);
        return p+shear*25+V{9,3,-11}*std::sin(.04f*layer);
    };
    float cell=g.detail==2?47.f:g.detail==1?66.f:91.f;
    add(wall,geo::contour("Phreatic roof and galleries",m.shale,{{-7090,-1600,-5450},{7070,2370,4440}},cell,field,warp,stop));
    Rng rng{g.seed+663};
    // Trace upward to the actual vault. Bury the roots of secondary
    // pendants in the rock even where the field is deeply corrugated.
    for(int i=0;i<530+455*g.detail;++i){
        if(i%96==0)check();
        V anchor{-3050+6150*rng.value(),386,-3170+5720*rng.value()};
        if(field(anchor)<90)continue;
        while(anchor.y<1930&&field(anchor)>-49)anchor.y+=39;
        if(anchor.y>=1930)continue;
        float h=106+490*sq(rng.value()),r=h*(.083f+.29f*rng.value());
        V tip=anchor+V{r*(rng.value()-.5f),-h,r*(rng.value()-.5f)};
        U seed=hash32(g.seed+i);
        if(i%29==0){
            sprayOf(roof,{anchor,tip,r*.61f,geo::Habit::Blade,i%3?1:5,rng.value()*tau},6,seed,true);
        }else{
            pendant(roof,anchor,tip,r,seed,i%7==0?m.travertine:m.shale);
            for(int k=0;k<g.detail+(i%5==0?4:0);++k){
                V p=anchor+around(tau*rng.value())*r;
                pendant(roof,p,p-up*(h*(.15f+.64f*rng.value())),r*.31f,seed+23+k,m.limestone);
            }
        }
    }
    // Off-axis chambers carry their own families of calcite columns.
    for(auto& chamber:voids){
        if(chamber.c.x==87||chamber.c.x==-2140)continue;
        for(int j=0;j<27+g.detail*14;++j){
            float a=tau*rng.value(),r=.49f+.455f*rng.value();
            V p=chamber.c+around(a)*chamber.r*r;
            float h=chamber.r.y*(1+.61f*rng.value());
            V base=p-up*chamber.r.y;
            float width=.038f*h+.075f*h*rng.value();
            // Leave the main throughways and the vertical plunge basin
            // open where two secondary galleries overlap the trunk.
            if(p.x>-2770&&p.x<-1340&&p.z>-1020&&p.z<660)continue;
            if(p.x>-1560&&p.x<2150&&p.z>-1490&&p.z<1420)continue;
            U seed=rng.key;
            // Overlapping passages can put a nominal floor in open
            // space. Trace down past the blend collar into solid rock.
            while(base.y>-1420&&field(base)>-74)base.y-=61;
            if(j%7){
                pendant(wall,base,p+up*(h-chamber.r.y),width,seed,j%4?m.basalt:m.travertine);
                continue;
            }
            // A flared shoulder carries the full cluster at the crown.
            // A pointed speleothem alone would leave the off-axis blades
            // suspended beside the tip of the support.
            std::array<geo::Section,8> shape{{{0,2.46f},{.21f,1.79f},{.55f,1.24f},{.71f,1.49f},
                {.85f,1.13f},{.94f,1.38f},{.985f,1.62f},{1,1.16f}}};
            auto support=geo::escarpment("Gallery chimney",m.limestone,shape,17+g.detail*6,28,seed,.47f,.19f);
            add(wall,std::move(support),solid,move(base)*scale({width,p.y-base.y+.12f*width,width}));
            stone(wall,p-up*(width*.48f),{1.68f*width,.87f*width,1.49f*width},seed+883,m.basalt,0);
            sprayOf(wall,{p-up*(.29f*width),p+up*(h*.38f)+around(a)*(h*.18f),width*.29f,geo::Habit::Spar,j%6,a},6,seed);
        }
    }
}

float bedHeight(float x,float z){
    V p{x,0,z};
    float shelf=geo::relief(p*.0032f,2981);
    float outside=std::max({(x-1460)/585.f,(-x-1110)/372.f,(-z-1450)/558.f,(z-1360)/445.f});
    float margin=smooth(0,1,outside+.29f*shelf);
    float saddle=1-smooth(25,136,std::abs(z+373));
    float outflow=smooth(-1210,-1490,x)*saddle;
    float shoal=1-smooth(91,508,length(p-V{7,0,154}));
    float channel=1-smooth(24,163,length(p-V{-32,0,-117}));
    return -172+36*shelf+22*shoal-76*channel+margin*(304+63*shelf)-outflow*(184+64*shelf);
}
void Basin::submerged(){
    using enum geo::Habit;
    geo::Sheet floor("Submerged potholes and channel bed");
    int nx=112+66*g.detail,nz=112+68*g.detail;
    for(int j=0;j<=nz;++j)for(int i=0;i<=nx;++i){
        float x=mix(-1530.f,2580.f,float(i)/nx),z=mix(2370.f,-2530.f,float(j)/nz);
        floor.point({x,bedHeight(x,z),z});
    }
    floor.rows(0,nx+1,nz,m.silt);
    U bottom=add(trenches,floor.take());
    // The rim is a fault scarp. A low saddle breaches it at the head of
    // the last waterfall. The rock continues to the lower lake.
    geo::Sheet lip("Western fault");
    for(int j=0;j<=36;++j)for(int i=0;i<=nz;++i){
        float z=mix(2370.f,-2530.f,float(i)/nz),t=j/36.f;
        float y=mix(bedHeight(-1530,z),-870.f,t);
        float x=-1530+smooth(0,.16f,t)*(54+geo::relief({2,.015f*y,z*.007f})*63);
        lip.point({x,y,z});
    }
    lip.rows(0,nz+1,36,m.basalt);add(trenches,lip.take());
    bridge(trenches,{-259,-201,-81},{147,-209,-148},158,51,22,g.seed+285);
    bridge(trenches,{-45,-204,293},{388,-162,345},97,34,17,g.seed+685);
    sprayOf(trenches,{{-111,-145,43},{-38,-12,68},14,Blade,0,.76f},16,g.seed+564);
    sprayOf(trenches,{{139,-152,119},{166,-9,65},17,Quartz,2,-.42f},17,g.seed+595);
    sprayOf(trenches,{{9,-134,-215},{-44,-18,-211},19,Spar,5,1.31f},14,g.seed+948);
    // Shallow mineral fans follow the rim of an older submerged sink.
    // Their collapsed pieces continue as a bed of irregular scree and silt.
    auto lakebed=support(bottom);
    Rng silt{g.seed+971};
    for(int i=0;i<428+498*g.detail;++i){
        float x=-216+423*silt.value(),z=-288+568*silt.value();
        V p{x,0,z};
        if(!lakebed.project(p)||p.y> -114)continue;
        float r=.91f+14*sq(silt.value());
        p.y-=.24f*r;
        U seed=silt.key;
        stone(trenches,p,{r*1.48f,r*.68f,r},seed,i%5?m.wet:m.travertine);
        if(i%17==0){
            float k=geo::relief(p*.009f,17);
            deposits(trenches,p,r*.82f,r*(1.38f+k),13,seed+337,i%2?5:1);
        }
    }
    sprayOf(trenches,{{-154,-173,106},{-110,-64,123},13,Quartz,5,.26f},14,g.seed+289);
    sprayOf(trenches,{{110,-154,69},{74,-71,23},11,Blade,1,.69f},21,g.seed+542);
    Rng rng{g.seed+778};
    for(int i=0;i<250+g.detail*222;++i){
        float x=mix(-1420.f,1800.f,rng.value()),z=mix(-1750.f,1490.f,rng.value());
        V p{x,bedHeight(x,z)-7,z};if(p.y>-25)continue;
        U seed=rng.key;
        float size=9+35*sq(rng.value());
        stone(trenches,p,{size,.7f*size,size},seed,m.wet);
        if(i%5==0){
            float h=std::min(-p.y-8,2.77f*size+38);
            V tip=p+V{h*(rng.value()-.5f),h,h*(rng.value()-.5f)};
            sprayOf(trenches,{p,tip,h*.119f,i%2?Blade:Quartz,i%6,rng.value()*tau},7,seed);
        }else if(i%4==0)pendant(trenches,p,p+up*size*2,size*.49f,seed);
    }
}
}
