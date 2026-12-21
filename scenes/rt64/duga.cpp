#include "site.hpp"
namespace astra::north {
namespace {
constexpr float pitch=23.6f, lift=13.7f, halfWidth=2.19f, depth=5.18f;
struct Module {
    U nearId,mid,farId;
    void put(Scene& s,U g,V offset)const{
        auto& o=s.objects[s.place(nearId,move(offset),g)];
        o.medium=mid;o.coarse=farId;
    }
};
// Four chord box towers, deeper along the array normal. The outer feet
// pick up the principal overturning load in an open, splayed first lift.
U tower(Site& a,int lod){
    auto& f=a.f;Builder b("Lattice / tower lift");
    for(int side:{-1,1})for(int rear:{-1,1}){
        V p{side*halfWidth,0,rear*depth};
        b.tube(p,p+y*lift,.287f,f.cast,lod==0?9:5,false);
        if(lod<2){
            b.tube(p,p+y*.414f,.351f,f.steel,8,false);
            b.box(p+y*(lift*.5f),{.708f,.539f,.852f},f.flange);
        }
        if(lod==0){
            for(int i=0;i<4;++i){
                V m=p+V{.152f*(i%2?1:-1),.614f+.067f*i,.265f*rear};
                b.tube(m,m+z*(.128f*rear),.069f,f.bolt,6);
            }
        }
    }
    for(float sign:{-1.f,1.f}){
        V front{sign*halfWidth,0,depth},back{sign*halfWidth,0,-depth};
        V high=y*lift;
        b.tube(front,back,.206f,f.truss,6,false);
        b.tube(front,back+high,.179f,f.truss,5,false);
        b.tube(back,front+high,.172f,f.flange,5,false);
        V origin{-halfWidth,0,sign*depth},q{halfWidth,0,sign*depth};
        for(int j=0;j<2;++j){
            V p=origin+high*(j*.5f),r=q+high*(j*.5f);
            b.tube(p,r,.196f,f.flange,6,false);
            b.tube(p,r+high*.5f,.13f,f.truss,5,false);
            b.tube(r,p+high*.5f,.113f,f.cast,5,false);
            if(lod==0)b.beam(p+high*.13f,r+high*.13f,.061f,.1f,f.steel);
        }
        if(lod<2)b.beam(front+high*.5f,back+high*.5f,.27f,.228f,f.truss);
    }
    if(lod<2){
        // Leave the hatch open through each landing. The safety cage faces
        // the walkway, with the back of the ladder tied to the upright.
        auto landing=[&](float a0,float a1){
            V c{-1.49f,0,(a0+a1)*.5f};
            b.box(c,{1.48f,.18f,a1-a0},f.truss);
            b.box(c+y*.122f,{1.42f,.064f,a1-a0-.08f},f.drift);
        };
        landing(-5.29f,-3.62f);landing(-2.64f,5.28f);
        for(float i:{-.812f,-2.166f})b.beam({i,0,-3.66f},{i,0,-2.58f},.102f,.16f,f.truss,y);
        if(!lod)rails(b,{-.79f,0,-5.14f},{-.79f,0,4.035f},f);
        for(float h:{0.f,lift*.5f}){
            V post{-halfWidth,h,-depth};
            b.beam(post,{-1.29f,h,-3.67f},.116f,.17f,f.steel,y);
            b.beam({-1.95f,h,-3.67f},{-.93f,h,-3.67f},.122f,.154f,f.flange,y);
        }
        ladder(b,{-1.41f,.05f,-3.31f},{-1.41f,lift,-3.31f},x,f,!lod);
    }
    return a.mesh(b);
}
U fence(Site& a,int lod){
    auto& f=a.f;Builder b("Lattice / overhead chord");
    for(float sign:{-1.f,1.f}){
        V start{halfWidth,0,sign*depth};
        V end{pitch-halfWidth,0,sign*depth};
        b.beam(start,end,.43f,.46f,f.flange,y);
        b.tube(start+y*1.69f,end+y*1.69f,.193f,f.truss,6,false);
        if(sign<0){
            b.tube(start,end+y*lift,.139f,f.cast,5,false);
            b.tube(end,start+y*lift,.14f,f.cast,5,false);
        }
        constexpr int count=8;
        for(int i=0;i<count;++i){
            V l=mix(start,end,i/float(count)),r=mix(start,end,(i+1)/float(count));
            b.tube(l+(i%2?y*1.69f:V{}),r+(i%2?V{}:y*1.69f),.142f,f.steel,5,false);
            if(lod==0)b.tube(l,l+y*1.69f,.093f,f.truss,5,false);
        }
        if(sign<0){
            int n=lod==2?7:22;
            for(int i=1;i<n;++i){
                V p=mix(start,end,float(i)/n);
                b.tube(p,p+y*lift,lod==2?.051f:.022f,f.truss,4,false);
            }
        }
    }
    if(lod<2){
        b.box({pitch*.5f,.21f,4.68f},{pitch,.113f,1.22f},f.cast);
        b.box({pitch*.5f,.301f,4.65f},{pitch,.072f,1.176f},f.drift);
        if(lod==0)rails(b,{halfWidth,.27f,4.076f},{pitch-halfWidth,.27f,4.076f},f);
    }
    return a.mesh(b);
}
U antenna(Site& a,int lod){
    auto& f=a.f;Builder b("Paired suspended wire baskets");
    // Two attenuated wire cages, on a projecting triangular bracket.
    V start{0,.81f,depth};
    V arm{0,1.28f,depth+6.31f};
    V centre{0,1.53f,depth+8.44f};
    for(float i:{-1.19f,0.f,1.19f})b.tube({i,0,depth},{i,1.75f,depth},.158f,f.cast,6);
    b.tube(start,arm,.227f,f.cast,7);
    b.tube({0,1.53f,depth},centre,.154f,f.truss,6);
    b.tube(start,centre,.123f,f.steel,6);
    b.tube(arm,centre,.17f,f.cold,7);
    b.tube({0,lift,depth},arm,.08f,f.truss,5,false);
    for(float side:{-1.f,1.f}){
        V outer{side*4.39f,1.53f,centre.z};
        V throat=centre+x*(side*.324f);
        V farRing=mix(throat,outer,.83f);
        b.tube(throat,outer,.134f,f.flange,6);
        b.tube(start+x*(side*1.19f),farRing,.095f,f.steel,5,false);
        b.tube(arm,farRing,.079f,f.truss,5,false);
        // Decreasing ring radius towards the phase centre. Even the far
        // proxy is open on both sides to preserve the view through the wall.
        int hoops=lod==0?5:lod==1?3:1;
        for(int j=1;j<=hoops;++j){
            float v=float(j)/hoops;
            V pos=mix(throat,outer,v);
            b.torus(1.293f*v+.05f,lod==2?.106f:.052f,f.steel,lod?8:14,4,move(pos)*ry(pi/2));
        }
        int n=lod==2?4:lod==1?6:12;
        for(int j=0;j<n;++j){
            float angle=j*tau/n;
            V p=outer+V{0,1.335f*std::cos(angle),1.335f*std::sin(angle)};
            b.tube(throat,p,lod?.067f:.043f,f.cold,4,false);
            if(!lod){
                V next=outer+V{0,1.335f*std::cos(angle+tau/n),1.335f*std::sin(angle+tau/n)};
                b.tube(mix(throat,p,.41f),next,.025f,f.steel,4,false);
            }
        }
    }
    return a.mesh(b);
}
}

void Site::array(){
    M centre=move(field)*ry(-.196f);
    U ruin=s.group("Duga / receiving curtain",root,centre);
    auto module=[&](auto build){
        U low=build(*this,2),middle=g.detail?build(*this,1):low;
        return Module{g.detail==2?build(*this,0):middle,middle,low};
    };
    auto upright=module(tower),span=module(fence),cage=module(antenna);
    Builder top("Upper walkway and lightning conductor");
    top.box({0,.14f,0},{4.94f,.341f,11.23f},f.cast);
    top.box({0,.364f,0},{4.9f,.105f,11.2f},f.drift);
    for(float side:{-1.f,1.f}){
        rails(top,{2.367f*side,.29f,-5.36f},{2.367f*side,.29f,5.36f},f);
        rails(top,{-2.33f,.29f,side*5.36f},{2.33f,.29f,side*5.36f},f);
    }
    top.cone({0,0,5},{0,5.34f,5},.167f,.055f,f.steel,7);
    top.tube({0,0,-4.53f},{0,2.68f,-4.53f},.167f,f.truss,6);
    U crown=mesh(top);
    // A single cast pedestal asset is shared by all four legs of each
    // bent. The anchor rods and cleats disappear before the shoe does.
    auto footing=[&](int lod){
        Builder b("Duga / concrete pedestal and riveted shoe");
        b.box(-y*2.78f,{4.02f,6.51f,4.07f},f.cut);
        b.box(y*.38f,{4.14f,.529f,4.22f},f.stone);
        b.box(y*.69f,{4.19f,.117f,4.32f},f.drift);
        b.box(y*.79f,{2.16f,.218f,2.16f},f.flange);
        if(lod<2){
            b.cone(y*.87f,y*1.27f,.836f,.665f,f.cast,12);
            for(float dx:{-1.f,1.f})for(float dz:{-1.f,1.f}){
                V stud{dx*.867f,.89f,dz*.867f};
                b.tube(stud,stud+y*.186f,.133f,f.steel,6);
                if(!lod){
                    b.tube(stud+y*.185f,stud+y*.275f,.081f,f.bolt,8);
                    b.beam({dx*.27f,.86f,dz*.943f},{dx*.13f,1.28f,dz*.53f},.129f,.173f,f.oxide,y);
                }
            }
        }
        return mesh(b);
    };
    U shoe=footing(g.detail==2?0:1),farShoe=footing(2);
    Module support{shoe,shoe,farShoe};
    auto curtain=[&](float start,int count,int n,const char* label){
        U group=s.group(label,ruin);
        Builder b("Poured feet and tie girders");
        for(int i=0;i<=count;++i){
            V base{start+pitch*i,13,0};
            auto seat=[&](float sign,float side){
                V a=base+V{sign*(halfWidth+1.13f),0,side*(depth+3.46f)};
                V g0=centre.point(a);
                float highest=survey(g0.x,g0.z);
                for(float dx:{-2.f,2.f})for(float dz:{-2.f,2.f}){
                    V g1=centre.point(a+V{dx,0,dz});
                    highest=std::max(highest,survey(g1.x,g1.z));
                }
                a.y+=std::min(-2.f,highest-g0.y+.28f);
                return a;
            };
            for(float sign:{-1.f,1.f})for(float side:{-1.f,1.f}){
                V p=base+V{sign*halfWidth,0,side*depth};
                V anchor=seat(sign,side);
                support.put(s,group,anchor);
                V shoeTop=anchor+y*1.02f;
                b.cone(shoeTop,p,.668f,.367f,f.flange,8);
                V opposite=base+V{sign*halfWidth,0,-side*depth};
                b.beam(opposite,shoeTop,.31f,.38f,f.truss);
                // Diagonal lands on the opposite shoe's own surveyed height.
                b.beam(p,seat(-sign,side)+y*1.02f,.27f,.32f,f.cast);
                if(g.detail)for(float u:{.11f,.77f}){
                    V t=mix(shoeTop,p,u),up=unit(p-shoeTop);
                    b.tube(t-up*.098f,t+up*.098f,mix(.727f,.444f,u),f.truss,8,false);
                }
            }
            // Access at the ends and intermediate expansion bays. The lower
            // run meets a snow-sheltered platform under the first truss.
            if(g.detail&&(i%4==0||i==count)){
                V entry=base+V{-1.41f,0,-3.31f},foot=entry;
                V global=centre.point(entry);
                foot.y+=std::min(-2.8f,survey(global.x,global.z)-global.y+.56f);
                b.box(foot+V{0,-.41f,.56f},{2.12f,.82f,2.28f},f.stone);
                b.box(foot+V{0,.031f,.56f},{2.16f,.066f,2.29f},f.drift);
                for(float w:{-.32f,.32f})b.beam(foot+V{w,0,-.371f},entry+V{w,0,-.371f},.075f,.1f,f.steel);
                ladder(b,foot,entry,x,f);
            }
            for(int j=0;j<n;++j){
                V p=base+y*(lift*j);
                upright.put(s,group,p);
                if(i==count)continue;
                span.put(s,group,p);
                for(float u:{.25f,.75f})cage.put(s,group,p+x*(pitch*u));
            }
            V roof=base+y*(lift*n);
            s.place(crown,move(roof),group);
            if(i%4==0)obstruction(group,roof+V{0,2.886f,-4.53f},1.26f,i*.217f,19);
            if(i!=count){
                for(float d:{depth,-depth})b.beam(roof+z*d,roof+x*pitch+z*d,.291f,.41f,f.truss);
                V edge=roof+x*(pitch*.5f)+z*(depth-.43f);
                b.box(edge+y*.149f,{pitch,.127f,1.16f},f.cast);
                b.box(edge+y*.25f,{pitch-.09f,.084f,1.138f},f.drift);
                if(g.detail)rails(b,roof+V{halfWidth,.177f,4.178f},roof+V{pitch-halfWidth,.177f,4.178f},f);
            }
        }
        add(b,group);
    };
    curtain(-249,13,10,"High span");
    curtain(87,8,6,"Low span");
}
}
