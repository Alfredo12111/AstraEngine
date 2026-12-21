#include "factory.hpp"
namespace astra::meridian {
void Factory::cage(){
    const U hull=scene.group("Observer / open drum",root);
    // Unroll the cylinder to compute shared vertices, then roll each point
    // back onto its radius. The total pitch is constrained to one full turn.
    const int count=12*gen.lattice;
    const float step=tau/count;
    const float pitch=step*shellRadius;
    const int rows=std::max(4,int(std::round((sleeveEnd-sleeveBase)/(pitch*.8660254f))));
    const float dz=(sleeveEnd-sleeveBase)/rows;
    std::array<Module,3> tiles;
    for(int style=0;style<3;++style)tiles[style]=levels(style==2?"Reinforced cell":style?"Inspection cell":"Open cell",[&](Builder& b,int quality){
        auto vertex=[&](int k,float size,float dr){
            float a=pi*(.5f+k/3.f);
            return polar(std::cos(a)*step*(size*.57735027f),shellRadius+pitch*dr,std::sin(a)*size*(dz/1.5f));
        };
        auto layer=[&](float outside,float inside,float front,float back,U skin,U edge){
            for(int k=0;k<6;++k){
                V a=vertex(k,outside,front),c=vertex(k+1,outside,front);
                V d=vertex(k+1,inside,front),e=vertex(k,inside,front);
                V f=vertex(k,outside,back),g=vertex(k+1,outside,back);
                V h=vertex(k+1,inside,back),i=vertex(k,inside,back);
                b.quad(a,c,d,e,skin);b.quad(i,h,g,f,edge);
                b.quad(c,a,f,g,edge);b.quad(e,d,h,i,edge);
            }
        };
        layer(1,.825f,0,.19f,m.steel,m.carbon);
        layer(.986f,.824f,-.046f,.001f,style==2?m.steel:m.alloy,m.dark);
        if(quality){
            layer(.852f,.768f,.19f,.27f,m.alloy,m.steel);
            layer(.986f,.891f,.24f,.30f,m.titanium,m.carbon);
            layer(.949f,.877f,-.055f,-.045f,m.carbon,m.dark);
            layer(.846f,.81f,-.057f,-.044f,style==1?m.window:m.ceramic,m.dark);
            layer(.966f,.955f,-.058f,-.044f,m.guide,m.steel);
            for(int i=0;i<6;++i){
                V x=vertex(i,.909f,-.057f),y=vertex(i+1,.909f,-.057f);
                V n=unit({x.x,x.y,0});
                b.tube(x,x-n*(pitch*.043f),pitch*.041f,m.alloy,6);
                if(style==1&&(i==2||i==5)){
                    b.beam(mix(x,y,.17f),mix(x,y,.83f),.036f*pitch,.022f*pitch,m.line,n);
                }
                if(quality>1){
                    b.tube(x-n*(pitch*.043f),x-n*(pitch*.051f),pitch*.022f,m.carbon,6);
                    b.tube(x-n*(pitch*.049f),x-n*(pitch*.064f),pitch*.013f,m.ivory,6);
                    V p=vertex(i,.788f,.032f),q=vertex(i+1,.788f,.032f);
                    b.beam(p,q,pitch*.045f,pitch*.028f,m.titanium,n);
                    if(style==2){
                        for(int j=1;j<6;++j){
                            float t=j/6.f;
                            V r=mix(vertex(i,.796f,.02f),vertex(i+1,.796f,.02f),t);
                            V s=mix(vertex(i,.796f,.20f),vertex(i+1,.796f,.20f),t);
                            b.beam(r,s,.029f*pitch,.044f*pitch,m.steel,{0,0,1});
                        }
                    }
                }
            }
        }
        if(style==2){
            for(float f:{-.075f,.075f}){
                V offset={0,0,f*pitch};
                V a=vertex(1,.82f,.20f),c=vertex(5,.82f,.20f);
                b.beam(a+offset,c+offset,.07f*pitch,.045f*pitch,m.steel,{1,0,0});
            }
        }
    });
    Module latches;
    if(gen.detail>1){
        // Stream an entire six-sided fastening/cable assembly as a unit.
        // Its broad backing flange stays in the permanent structural mesh.
        Builder b("Service loom / latches");
        auto corner=[&](int k,float inset,float dr){
            float a=pi*(.5f+k/3.f);
            return polar(std::cos(a)*step*(inset*.57735027f),shellRadius+pitch*dr,std::sin(a)*inset*(dz/1.5f));
        };
        for(int i=0;i<6;i++){
            V a=corner(i,.908f,-.067f),c=corner(i+1,.908f,-.067f);
            V dir=unit(c-a),n=unit(V{a.x+c.x,a.y+c.y,0}),across=unit(cross(dir,n));
            for(int j:{-1,1}){
                V delta=across*(j*.0105f*pitch);
                b.tube(mix(a,c,.1f)+delta,mix(a,c,.9f)+delta,.0062f*pitch,j>0?m.titanium:m.steel,7);
            }
            for(float t:{.17f,.5f,.83f}){
                V p=mix(a,c,t);
                b.beam(p-dir*(.013f*pitch),p+dir*(.013f*pitch),pitch*.051f,pitch*.042f,m.alloy,n);
                b.beam(p-dir*(.007f*pitch)-n*(.021f*pitch),p+dir*(.007f*pitch)-n*(.021f*pitch),pitch*.047f,pitch*.007f,m.silicon,n);
            }
        }
        latches.fine=store(std::move(b));
    }
    for(int j=0;j<rows;++j){
        float z=sleeveBase+(j+.5f)*dz;
        U course=scene.group("Course "+std::to_string(j+1),hull,move({0,0,z})*rz(.5f*step*(j%2)));
        for(int k=0;k<count;++k){
            U id=U(j*count+k);
            int style=(k+3*j)%8==2?2:((k+j)%4==1?1:0);
            set(tiles[style],course,rz(k*step),.85f+noise(id,8)*.25f);
            if(latches.fine!=none&&j>0&&j+1<rows&&style!=1)
                set(latches,course,rz(k*step),.86f+noise(id,23)*.12f,24.f);
        }
    }
    // Compression rings collect the hexagons at both ends. An inner race
    // supports a service bogie which sweeps the rim.
    auto collar=levels("Keyed compression race",[&](Builder& b,int detail){
        float a=step*.5f,r=shellRadius;
        b.arc(r-48,r+115,-90,13,-a,a,m.dark,5,{},false);
        b.arc(r-70,r+130,-102,-73,-a,a,m.steel,5,{},false);
        b.arc(r-44,r+78,13,38,-a*.928f,a*.928f,m.dark,4);
        b.arc(r-40,r-20,38,45,-a*.94f,a*.94f,m.line,4);
        b.arc(r-16,r+9,38,42,-a*.83f,a*.83f,m.carbon,4);
        b.arc(r-65,r-42,-66,8,-a*.92f,a*.92f,m.dark,4);
        b.arc(r-78,r-64,-58,-47,-a,a,m.line,5,{},false);
        b.arc(r-90,r-66,-28,-14,-a,a,m.steel,5,{},false);
        if(detail){
            b.arc(r+115,r+165,-65,13,-a*.8f,a*.8f,m.steel,4);
            b.arc(r+19,r+52,38,45,-a*.82f,a*.82f,m.carbon,4);
            for(int i=-3;i<=3;i++){
                float angle=i*a*.19f;
                radial(b,angle,r+37,44,16,pitch*.042f,4,i==0?m.window:m.titanium);
            }
            if(detail==2){
                for(int i=-6;i<=6;++i){
                    float angle=i*a*.137f;
                    radial(b,angle,r+135,-76,41,pitch*.03f,40,m.alloy);
                }
                b.torus(r-64,6,m.steel,8,8,move({0,0,-6}),-a,a);
            }
        }
    });
    U pillars=scene.group("Axial backbones",hull);
    Module stiffener=levels("Vacuum spine",[&](Builder& b,int detail){
        const float r=shellRadius+pitch*.3f+40;
        girder(b,{r,0,sleeveBase},{r,0,sleeveEnd},84,64,12,rows,m.steel,m.ceramic,detail,{1,0,0});
        b.tube({r,0,sleeveBase},{r,0,sleeveEnd},21,m.alloy,12);
        for(int j=0;j<=rows;++j){
            float z=sleeveBase+j*dz;
            b.box({r,0,z},{100,100,18},m.dark);
            if(detail)b.tube({r,0,z-19},{r,0,z+19},28,m.titanium,12);
        }
    });
    for(int i=0;i<count;++i){
        M turn=rz(i*step);
        set(collar,hull,move({0,0,sleeveBase})*turn);
        set(collar,hull,move({0,0,sleeveEnd})*turn*rx(pi));
        if(i%gen.lattice==0)set(stiffener,pillars,turn);
    }
    Module sled=levels("Rim trolley",[&](Builder& b,int q){
        b.box({1138,0,1280},{30,72,42},m.dark);
        b.box({1117,0,1285},{18,59,33},m.ceramic);
        b.box({1107,0,1285},{4,53,12},m.silicon);
        for(float y:{-20.f,20.f}){
            b.box({1104,y,1285},{4,6,10},m.line);
            if(q)b.tube({1149,y,1266},{1149,y,1294},6,m.titanium,10);
        }
    });
    for(int i=0;i<3;++i){
        U train=scene.group("Track inspection",hull,rz(tau*i/3),turning(.024f,.34f));
        set(sled,train);
    }
}
}
