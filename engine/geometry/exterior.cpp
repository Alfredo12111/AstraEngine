#include "exterior.hpp"
#include "engine/environment/atmosphere.hpp"
namespace astra::exterior {
namespace {
constexpr V x{1,0,0},y{0,1,0},z{0,0,1};
}
void Fabric::fence(Builder& b,float len,int n,U seed,bool wreck,bool solid)const{
    Rng r{seed};
    float width=len/n;
    V last{},post{};
    for(int i=0;i<=n;++i){
        float fall=wreck?sq(sq(r.value())):0;
        float height=(solid?2.32f:1.992f)-fall*.928f;
        V foot{i*width,-.19f,0};
        post=foot+V{.422f*fall,height+.24f,-.46f*fall};
        b.beam(foot,post,solid?.224f:.107f,solid?.213f:.103f,solid?concrete:oxide,z);
        b.box(post+y*.037f,solid?V{.247f,.074f,.25f}:V{.123f,.067f,.124f},snow);
        if(!solid||i%3==0)b.beam(post,post+y*.363f+z*.212f,.061f,.06f,steel);
        if(!i){last=post;continue;}
        V start=foot-x*width;
        bool gone=wreck&&r.value()<.116f;
        if(solid&&!gone){
            b.box(foot-x*(width*.5f)+y*1.275f,{width-.19f,2.361f,.127f},concrete);
            b.box(foot-x*(width*.5f)+y*2.47f,{width-.182f,.122f,.211f},powder);
            for(int row=0;row<3;++row)for(int j=0;j<5;++j){
                V a=start+y*(.18f+row*.716f)+x*(.14f+j*(width-.284f)/5)+z*.076f;
                V w=x*((width-.284f)*.2f),h=y*.706f;
                V tip=a+(w+h)*.5f+z*.149f;
                b.tri(a,a+w,tip,concrete);b.tri(a+w,a+w+h,tip,concrete);
                b.tri(a+w+h,a+h,tip,concrete);b.tri(a+h,a,tip,concrete);
            }
        }else if(!gone){
            V high=last-y*.129f,end=post-y*.126f;
            if(wreck&&r.value()<.21f)end.y*=.231f;
            V low=start+y*.34f,far=foot+y*.35f;
            b.beam(high,end,.053f,.076f,oxide);b.beam(low,far,.049f,.056f,oxide);
            for(int k=1;k<=4;++k){
                float d=k*.2f;
                b.tube(mix(low,high,d),mix(far,end,d),.018f,oxide,4,false);
            }
            for(int k=0;k<12;++k){
                V p=mix(low,far,k/12.f),q=mix(high,end,k/12.f);
                b.tube(p,q,.012f,joint,4,false);
                if(k%3==0)b.tube(p,mix(high,end,(k+3)/12.f),.018f,oxide,4,false);
            }
        }
        if(!solid){
            for(float h:{.15f,.361f}){
                V p=last+V{0,h,.58f*h},q=post+V{0,h,.58f*h};
                V k=(p+q)*.5f-y*(gone?.83f:.07f+r.value()*.11f);
                if(!gone)b.tube(p,k,.019f,steel,4,false);
                b.tube(q,k,.018f,steel,4,false);
            }
        }
        last=post;
    }
}
void Fabric::sign(Builder& b,V base,float tilt,bool aged)const{
    M m=move(base)*rz(tilt);
    b.box(m.point({0,.981f,0}),{.103f,2.17f,.119f},oxide,m);
    M p=m*move({0,1.7f,.094f})*ry(aged?.26f:0);
    b.box(p.o,{1.32f,.92f,.084f},aged?oxide:steel,p);
    b.box(p.point({0,0,.048f}),{1.219f,.811f,.024f},enamel,p);
    b.box(p.point({0,.465f,0}),{1.336f,.082f,.143f},snow,p);
    V a=p.point({-.551f,-.236f,.071f}),c=p.point({.046f,-.236f,.071f}),d=p.point({-.25f,.297f,.071f});
    for(auto edge:{std::pair{a,c},std::pair{a,d},std::pair{c,d}})b.beam(edge.first,edge.second,.056f,.021f,dark,p.z);
    b.box(p.point({-.251f,-.02f,.073f}),{.046f,.181f,.029f},joint,p);
    b.box(p.point({-.251f,-.155f,.075f}),{.053f,.044f,.031f},joint,p);
    for(int j=0;j<5;++j){
        float w=j==0?.432f:j==4?.221f:.389f;
        b.box(p.point({.326f,.238f-.113f*j,.078f}),{w,j==0?.067f:.034f,.036f},aged?oxide:joint,p);
    }
    if(aged)for(int j=0;j<18;++j){
        float h=uniform(j)*.36f;
        b.box(p.point({uniform(j+17)*1.13f-.562f,.368f-.5f*h,.107f}),{.013f,h,.017f},oxide,p);
    }
}
void Fabric::apron(Builder& b,V p,int n,int m,float d,U seed,bool wreck)const{
    Rng r{seed};
    b.box(p-y*.438f,{d*n,.851f,d*m},joint);
    for(int i=0;i<n;++i)for(int j=0;j<m;++j){
        V c=p+V{d*(i-.5f*(n-1)),0,d*(j-.5f*(m-1))};
        float k=(r.value()-.5f)*(wreck?.102f:.018f);
        M tilt=rz(k*.39f)*rx(k*.19f);
        b.box(c-y*.078f,{d-.043f,.238f,d-.043f},r.value()<.84f?concrete:joint,tilt);
        bool covered=r.value()<.36f;
        if(covered&&wreck){
            // Freeze-thaw deposits, partially buried slab corners.
            geometry::sheet(b,9,9,false,powder,[&](float u,float v){
                V point{(u-.5f)*d,0,(.5f-v)*d};
                float k=field2(.731f*(point.x+c.x),1.26f*(point.z+c.z));
                float rim=std::max(std::abs(2.f*u-1),std::abs(2.f*v-1));
                point.y=.145f*(k-.011f)-.191f*smooth(.84f,1.f,rim);
                return c+tilt.vec(point);
            });
        }else if(covered)b.box(c+y*.077f,{d-.141f,.114f,d-.127f},powder,tilt);
        b.box(c+z*(d*.5f)+y*.034f,{d,.096f,.073f},snow);
        b.box(c+x*(d*.5f)+y*.034f,{.078f,.088f,d},snow);
        if(!wreck||r.value()>.79f)continue;
        V cur=c+tilt.vec({(r.value()-.5f)*d,.046f,-d*.5f});
        for(int t=0;t<9;++t){
            V next=cur+tilt.vec({(r.value()-.52f)*.64f,0,d/9});
            b.beam(cur,next,.033f+r.value()*.056f,.016f,oxide,tilt.y);
            if(r.value()<.27f)b.beam(next,next+tilt.vec({.487f,0,.289f}),.029f,.011f,joint,tilt.y);
            cur=next;
        }
    }
}
void Fabric::drift(Builder& b,V centre,V radii,float angle,U seed)const{
    float t=uniform(seed)*tau;
    M local=move(centre)*ry(angle)*scale(radii);
    int sides=radii.x>1.2f?34:22;
    geometry::sheet(b,sides,9,true,seed%3?snow:powder,[&](float u,float v){
        float a=u*tau,fx=std::cos(a),fz=std::sin(a);
        float wave=.119f*std::sin(3*a+t)+.066f*std::cos(6*a+t);
        float r=(1-v)*(1+wave*(1-v));
        float dx=fx*r-.235f*v*v,dz=fz*r;
        float ripple=field2(dx*2.23f+t,dz*3.62f);
        float peak=sq(v)*(3-2*v);
        return V{dx,peak*(.974f+.22f*ripple)-.361f,dz};
    },local);
}
}
