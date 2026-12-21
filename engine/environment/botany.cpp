#include "botany.hpp"
namespace astra::botany {
namespace {
constexpr V up{0,1,0};
V flat(float turn){return {std::cos(turn),0,std::sin(turn)};}
struct Tree {
    Species type;
    const Bark& f;
    U seed;
    float lean,direction,apron,spread,load;
    V trunk(float t)const{
        return up*(16*t)+flat(direction)*(lean*t*t)+flat(direction+1.71f)*(.14f*std::sin(t*5));
    }
    // Alternate irregular radial sprays. Each bough is bent under its load
    // with lifted tips. Snow caps have a lip, leaving dark needles below.
    void plume(Builder& b,V root,V end,V side,float width,float sag,U key,int lod)const{
        Rng r{key};
        V along=end-root;
        float lengthB=length(along);
        float spreadK=width*(.42f+load*.55f);
        V inner=root+along*.28f-up*(sag*.61f),mid=root+along*.61f-up*sag;
        V lt=inner-side*width,rt=inner+side*width;
        U green=r.value()<.42f?f.tips:f.needles;
        float drop=.07f+width*.77f;
        if(lod==2){
            V pt=mid-up*(drop*.83f);
            b.tri(root,lt,pt,green);b.tri(root,pt,rt,green);
            b.tri(lt,pt,end,green);b.tri(pt,rt,end,green);
            if(r.value()<load*.81f)b.tri(root,inner+side*spreadK,end+up*.031f,f.ice);
            return;
        }
        if(lod==1){
            V left=mid-side*(width*.64f),right=mid+side*(width*.65f);
            V keel=mid-up*drop;
            b.quad(root,lt,left,keel,green);b.quad(root,keel,right,rt,green);
            b.tri(left,keel,end,green);b.tri(right,end,keel,green);
            b.quad(root,rt,mid,lt,green);b.quad(lt,left,mid,root,green);
            b.quad(rt,root,mid,right,green);
            b.tri(mid,left,end,green);b.tri(mid,end,right,green);
            if(r.value()<load){
                V lo=inner-side*spreadK,hi=inner+side*spreadK;
                V ridge=mid+up*std::min(.156f,.055f+width*.22f);
                V apex=root+up*.089f;
                b.tri(apex,lo,ridge,f.snow);b.tri(ridge,hi,apex,f.ice);
                b.quad(lo,left,ridge,apex,f.ice);b.quad(hi,apex,ridge,right,f.snow);
                b.tri(ridge,left,end+up*.035f,f.snow);b.tri(right,ridge,end+up*.035f,f.ice);
            }
            return;
        }
        // Fine sprays are open all the way to the heart of the tree. A
        // curved leader carries alternating fans of smaller trailing shoots.
        // Snow bridges adjacent twigs on top and droops over their edges.
        float countF=lengthB*3.47f;
        int count=std::clamp(int(countF),4,11);
        auto centre=[&](float t){
            return root+along*t-up*(sag*3.26f*t*(1.f-t))+side*(.076f*std::sin(t*5.f+key%6));
        };
        for(int j=0;j<3;++j){
            float h=j/3.f;
            b.cone((j?centre(h):root),centre(h+.333333f),.043f-.031f*h,.032f-.031f*h,f.twig,4,false);
        }
        float spacing=lengthB/count;
        float tipLoad=std::clamp(.53f+lengthB*.33f,.59f,1.53f);
        bool snowy=r.value()<load;
        for(int i=0;i<count;++i)for(float sign:{-1.f,1.f}){
            float t=.09f+.91f*(i+.6f*r.value())/count;
            V joint=centre(t);
            V axis=unit(centre(t+.03f)-centre(t-.03f));
            float reach=(.62f+.68f*r.value())*width*(.75f-.45f*t);
            float fan=(.246f+.258f*r.value())*spacing+.028f;
            float depth=(.14f+.37f*r.value())*tipLoad*(1.14f-.52f*t);
            V adv=axis*(reach*.456f+spacing*.45f)+side*(reach*sign);
            V knuckle=joint+adv*.72f-up*(depth*.31f);
            V tip=joint+adv+axis*(.088f+fan)-up*(depth*(.76f+r.value()*.67f));
            V upper=knuckle+axis*fan,lower=knuckle-axis*fan;
            V lip=(upper+lower)*.5f+up*(.04f+fan*.32f);
            U bark=r.value()>.43f?green:f.tips;
            b.tri(joint,lower,tip,bark);b.tri(joint,tip,upper,green);
            b.tri(lower,upper,tip,bark);
            for(int k=0;k<3;++k){
                V v=mix(lower,upper,k*.5f);
                V shoot=mix(v,tip,.56f+.71f*r.value())+side*(sign*r.value()*.16f)-up*(.097f*r.value());
                b.tri(v-axis*.064f,shoot,v+axis*.066f,k==0?green:bark);
            }
            if((snowy&&r.value()<.84f)||r.value()<load*.39f){
                V ridge=joint+up*(.171f*tipLoad*(1.f-.62f*t));
                V snow=mix(knuckle,tip,.393f)+up*.02f;
                V tail=lower-axis*.063f,fore=upper+axis*.06f;
                b.tri(ridge,tail,lip,f.ice);b.tri(ridge,lip,fore,f.snow);
                b.tri(lip,tail,snow,f.snow);b.tri(fore,lip,snow,f.ice);
                b.tri(joint,tail,ridge,f.ice);b.tri(fore,joint,ridge,f.ice);
            }else b.tri(joint,upper,lower,f.tips);
        }
    }
    Mesh conifer(int lod)const{
        bool tall=type==Species::Pine;
        Builder b(tall?"Scots pine":"Norway spruce");
        bool near=!lod;
        int stages=near?15:lod==1?10:4;
        for(int j=0;j<stages;++j){
            float v=float(j)/stages,q=float(j+1)/stages;
            b.cone(trunk(v)-(j?V{}:up*1.4f),trunk(q),.242f-.205f*v,.242f-.205f*q,f.dark,near?9:5,false);
        }
        int whorls=lod==2?9:tall?17:22;
        float angle=direction;
        for(int j=0;j<whorls;++j){
            Rng r{hash32(seed+U(j)*5281)};
            float u=(j+.51f*r.value())/whorls;
            float h=mix(apron,.981f,u);
            float radius=spread*std::pow(1.f-u,tall?.44f:.77f)*(.84f+.29f*r.value());
            if(tall)radius*=.56f+.44f*std::sin(u*3.14f);
            angle+=1.771f+r.value()*.53f;
            int branches=(lod==2?5:6)+int(r.value()*3);
            for(int i=0;i<branches;++i){
                float az=angle+(i+r.value()*.4f)*tau/branches;
                float extent=radius*(.47f+.77f*r.value());
                V p=trunk(h)+up*((r.value()-.5f)*.34f);
                float dy=(tall?.46f:-.602f)+1.19f*u-.41f*load+(r.value()-.5f)*.57f;
                V end=p+flat(az)*extent+up*dy;
                float wide=(.196f+.133f*r.value())*extent+.086f;
                plume(b,p,end,flat(az+pi/2),wide*(lod==2?1.39f:1.f),(.072f+.125f*r.value())*extent,
                      hash32(seed+17321*j+113*i),lod);
                if(near&&j<whorls/2&&i%3==0){
                    V branch=mix(p,end,.57f)-up*(extent*.172f);
                    plume(b,branch,branch+flat(az-.69f)*(.55f*extent)-up*.35f,flat(az+.881f),
                          wide*.51f,.077f*extent,seed+337*i+643*j,0);
                }
            }
        }
        if(near)for(int k=0;k<23;++k){
            V root=trunk(apron*(.4f+k*.026f));
            b.cone(root,root+flat(k*2.237f)*(.35f+uniform(seed+k)*.631f)-up*.28f,.068f,.014f,f.twig,5,false);
        }
        return b.take();
    }
    // A primary limb forks into a lateral spray and a thinner leader.
    // Pendulous terminal shoots are restricted to the last two levels.
    void forks(Builder& b,V p,V vector,float size,int depth,int lod,U key)const{
        Rng r{key};
        V end=p+vector,base=unit(vector);
        float extent=length(vector);
        if(depth==0){
            V perp=tangent(vector)*size*1.48f;
            b.tri(p-perp,end,p+perp,f.twig);
            b.tri(p-unit(cross(base,perp))*size,end,p+unit(cross(base,perp))*size,f.twig);
            return;
        }
        U m=depth>=3?f.light:f.twig;
        b.cone(p,end,size,size*.66f,m,lod?4:6,false);
        if(!lod&&depth>=2&&std::abs(base.y)<.77f)b.cone(p+up*size,end+up*(size*.73f),size*.62f,size*.33f,f.ice,4,false);
        for(int k=0;k<(depth==2&&lod==0?3:2);++k){
            float angle=r.value()*tau;
            float spreadK=k==0?.35f:.91f;
            V axis=unit(base+flat(angle)*spreadK+up*(depth<=2?-.53f:.46f));
            float reach=extent*(.46f+.44f*r.value());
            forks(b,k?mix(p,end,.71f):end,axis*reach,size*(k?.56f:.74f),depth-1,lod,hash32(key+3543*k));
        }
    }
    Mesh birch(int lod)const{
        bool hedge=type==Species::Willow;
        Builder b(hedge?"Frozen willow":"Silver birch");
        int n=hedge?7:lod==2?6:13;
        for(int j=0;j<n;++j){
            float lo=float(j)/n,hi=float(j+1)/n;
            if(!hedge)b.cone(trunk(lo)-(j?V{}:up*.82f),trunk(hi),.21f-.178f*lo,.21f-.178f*hi,f.light,lod?5:9,false);
            float angle=direction+2.54f*j;
            float reach=hedge?.67f+uniform(j+seed)*.44f:1.34f+uniform(j+seed)*1.45f;
            V p=hedge?flat(angle)*.29f-up*.25f:trunk(.24f+.72f*lo);
            V v=unit(flat(angle)*(.75f-.33f*lo)+up*(.56f+.55f*lo))*reach;
            forks(b,p,v,hedge?.054f:.119f-.079f*lo,hedge?std::max(1,3-lod):5-2*lod,lod,seed+1771*j);
        }
        return b.take();
    }
    Mesh make(int lod)const{return type==Species::Birch||type==Species::Willow?birch(lod):conifer(lod);}
};
}
Crown grow(Scene& s,Species species,const Bark& f,U seed,int detail){
    Rng r{seed};bool tall=species==Species::Pine;
    Tree tree{species,f,seed,(r.value()-.5f)*1.52f,r.value()*tau,
        (tall?.42f:.111f)+r.value()*.21f,2.54f+1.18f*r.value(),.61f+.32f*r.value()};
    U low=s.asset(tree.make(2));
    U medium=detail?s.asset(tree.make(1)):low;
    U fine=detail>1?s.asset(tree.make(0)):medium;
    return {fine,medium,low};
}
U Crown::plant(Scene& s,U parent,M local,float tint)const{
    U index=s.place(fine,local,parent);
    auto& stem=s.objects[index];stem.tint=tint;
    if(fine!=middle)stem.medium=middle;
    if(fine!=far)stem.coarse=far;
    return index;
}
U meadow(Scene& scene,const Bark& f,U seed){
    Rng r{seed};Builder b("Dead sedge grass");
    for(int i=0;i<64;++i){
        V p=flat(tau*r.value())*r.value()*.72f-up*.099f;
        float height=.14f+.49f*r.value();
        V stem=(up+flat(tau*r.value())*.5f)*height;
        V head=p+stem+V{.11f,0,-.042f};
        V tip=head+V{r.value()*.238f,height*.31f,0};
        V edge=flat(tau*r.value())*.021f;
        b.quad(p-edge,p+edge,head+edge*.44f,head-edge*.44f,f.dark);
        b.tri(head-edge*.47f,head+edge*.47f,tip,i%8?f.twig:f.ice);
        if(i%6==0)b.cone(head,tip,.023f,.011f,f.tips,4,false);
    }
    return scene.asset(b.take());
}
}
