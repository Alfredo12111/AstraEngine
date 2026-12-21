#include "engine/render/render.hpp"
namespace astra {
void Settings::validate()const{
    auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
    if((samples!=1&&samples!=2&&samples!=4&&samples!=6&&samples!=12)||spp<1||spp>256||bounces<1||bounces>12||
       localLights<0||localLights>8||U(integrator)>2||!in(ao,0,5000)||!in(sunScale,0,30)||!in(skyScale,0,30)||
       !in(temporal,0,.96f)||!in(lod,.1f,16)||!in(stopError,0,1))throw std::runtime_error("Out of range render settings");
    if(U(ascii.mapping)>2||U(ascii.palette)>3||!in(ascii.exposure,.001f,100)||!in(ascii.contrast,.25f,3)||
       !in(ascii.edges,0,2)||!in(ascii.bloom,0,1)||!in(ascii.stability,0,1))
        throw std::runtime_error("Out of range character mapping");
}
float film(float input,float exposure){
    float x=std::max(0.f,input*exposure);
    return std::sqrt(sat(x*(2.51f*x+.03f)/(x*(2.43f*x+.59f)+.14f)));
}
void computeHistory(const FrameInput& frame,std::vector<Feature>& now,const std::vector<Feature>& past,Jobs& jobs){
    int w=frame.view.cols,h=frame.view.rows;
    if(frame.reset||!frame.settings.reprojection||frame.settings.temporal==0||past.size()!=now.size())return;
    jobs.parallel(h,[&](int y){
        for(int x=0;x<w;++x){
            Feature& v=now[y*w+x];V prev=v.motion.xyz;
            if(prev.z<=0||prev.x<0||prev.x>=w||prev.y<0||prev.y>=h)continue;
            auto& p=past[int(prev.y)*w+int(prev.x)];
            if(v.tag.x!=p.tag.x||v.tag.y!=p.tag.y||std::abs(v.radiance.w-p.radiance.w)>.28f)continue;
            if(v.tag.x&&(dot(v.normal.xyz,p.normal.xyz)<.91f||std::abs(p.normal.w-prev.z)>.018f*prev.z+.002f))continue;
            float diff=std::abs(luma(p.radiance.xyz)-luma(v.radiance.xyz))/(.07f+luma(v.radiance.xyz)+luma(p.radiance.xyz));
            float amt=std::min(frame.settings.temporal,p.motion.w/(p.motion.w+1.f))*(1-smooth(.17f,.69f,diff));
            if(!v.tag.x)amt*=.66f*(1-smooth(.023f,.15f,diff));
            v.radiance.xyz=mix(v.radiance.xyz,p.radiance.xyz,amt);
            v.motion.w=1+amt*p.motion.w;
            float movement=sq(prev.x-x-.5f)+sq(prev.y-y-.5f);
            float blend=amt/(1+movement*3);
            for(int k=0;k<12;++k)v.pattern[k]=mix(v.pattern[k],p.pattern[k],blend);
        }
    });
}
Cell mapCell(int x,int y,const FrameInput& frame,const std::vector<Feature>& input,const Grid& past,const Atlas& atlas,bool outdoor,bool optical){
    const auto& cfg=frame.settings.ascii;int w=frame.view.cols,h=frame.view.rows;
    int id=y*w+x;const Feature& f=input[id];
    float avg=luma(f.radiance.xyz),exposure=cfg.exposure;
    auto read=[&](int i,int j){return std::clamp(j,0,h-1)*w+std::clamp(i,0,w-1);};
    int ids[4]={read(x-1,y),read(x+1,y),read(x,y-1),read(x,y+1)};
    float light=0,edge=0,local=0;float neighbor[4]{};
    if(avg>0||f.tag.x||cfg.bloom>0){
        for(int j=0;j<4;++j){
            auto& t=input[ids[j]];float d=luma(t.radiance.xyz);
            neighbor[j]=film(d,exposure);local+=neighbor[j]*.25f;
            light+=std::min(std::max(d*exposure-1.4f,0.f),4.f);
            if(!f.tag.x||cfg.edges==0)continue;
            float diff=1-dot(t.normal.xyz,f.normal.xyz);
            float front=(t.normal.w-f.normal.w)/std::max(f.normal.w,.01f);
            edge=std::max(edge,!t.tag.x?1.f:std::max(sat(front*6),sat(diff)*.55f));
        }
    }
    float glow=std::min(light*.0625f*cfg.bloom,.18f);
    if(!f.tag.x&&avg<=.00001f&&glow<.018f)return space;
    float tone=film(avg,exposure);
    // Preserve sub-cell negative space. A pin light occupying one stratum
    // must not turn an entire beam or partial silhouette solid white.
    float sub[12],filtered=0;
    for(int j=0;j<12;++j){sub[j]=film(f.pattern[j],exposure);filtered+=sub[j];}
    if(f.tag.x)tone=mix(tone,filtered/12,.76f);
    if(f.tag.x){
        tone+=(outdoor?.31f:.089f)*(tone-local);
        tone+=(outdoor?.46f:1.f)*cfg.edges*edge*(.059f+.092f*tone);
        tone=std::max(tone,.021f*std::sqrt(f.radiance.w));
    }
    if(optical){
        // A narrow reflected glint may span only one of the twelve
        // probes. Retain its peak without flattening neighbouring edges.
        float hi=*std::max_element(sub,sub+12);
        float glossy=1.f-smooth(.14f,.49f,f.albedo.w);
        float glint=glossy*smooth(.46f,.94f,hi)*sat(hi-filtered/12.f);
        tone+=.226f*(tone-local)+.25f*glint;
    }
    tone=std::pow(sat(tone+glow),cfg.contrast);
    // A gentle toe and shoulder for the narrower outdoor exposure range.
    if(outdoor&&!cfg.uniformInk)tone=sat(tone*(0.589f+0.472f*smooth(0.391f,0.918f,tone)));
    // Without dimmable foregrounds the lightest mark has a non-zero
    // physical coverage. Split its first quantization interval with space.
    float floor=cfg.uniformInk&&f.tag.x?std::clamp(atlas.glyphs.front().base.xyz.y*.62f,.061f,.125f):.021f;
    if(tone<floor)return space;
    float density=cfg.uniformInk?tone:std::pow(tone,.57f);
    density=std::clamp(density,.035f,1.f);
    if(outdoor&&!cfg.uniformInk){
        float variant=uniform(U(id)*39829u+24979u);
        float soft=1.f-smooth(.02f,.69f,edge);
        float fog=1.f-smooth(.13f,.42f,f.radiance.w);
        float fill=0.218f+0.195f*variant+0.126f*soft+0.323f*fog;
        density=std::clamp(tone+.015f+(1.f-tone)*fill,.048f,1.f);
    }
    if(optical&&!cfg.uniformInk){
        float soft=1.f-smooth(.03f,.71f,edge);
        float fill=.29f+.196f*soft+.221f*uniform(U(id)*39829u+24979u);
        density=std::clamp(tone+(1.f-tone)*fill,.048f,1.f);
    }
    U best=atlas.ramp[byteChannel(density)];
    int last=0;
    if(!frame.reset&&f.motion.w>1.001f&&past.cols==w&&past.rows==h){
        int px=int(f.motion.xyz.x),py=int(f.motion.xyz.y);
        if(px>=0&&py>=0&&px<w&&py<h)last=code(past.cells[py*w+px]);
    }
    if(cfg.mapping!=Mapping::Density){
        float mask[12],mu=0,energy=0,cx=0,cy=0;
        float dx=neighbor[1]-neighbor[0],dy=neighbor[3]-neighbor[2];
        for(int k=0;k<12;++k){
            float xk=float(k%3)-1,yk=(float(k/3)-1.5f)*.6666667f;
            float s=sub[k];
            float v=s+.13f*(xk*dx+yk*dy);
            mask[k]=v;mu+=v;cx+=xk*v;cy+=yk*v;
        }
        cx/=std::max(mu,.2f);cy/=std::max(mu,.2f);
        mu/=12;
        for(float& v:mask){v-=mu;energy+=v*v;}
        float norm=1/std::sqrt(energy+.0001f);
        float signal=sat(std::sqrt(energy)*1.8f);
        float weight=signal*(cfg.mapping==Mapping::Shape?.21f:.11f)*(.5f+.5f*cfg.edges);
        // Keep peers of the closest measured ink weight in the search,
        // including sparse alphabets containing just two oriented strokes.
        float band=std::abs(atlas.glyphs[best].base.xyz.y-density)+.075f+.27f*signal;
        // Project the ink covariance onto the local edge tangent. A
        // double-angle representation is invariant to stroke reversal.
        float gx=dx+.94f*cx,gy=dy+.94f*cy;
        float inv=1.f/(gx*gx+gy*gy+.016f);
        float cos2=(gx*gx-gy*gy)*inv,sin2=2*gx*gy*inv;
        float directionWeight=weight*(cfg.mapping==Mapping::Edges?.94f:.24f);
        float score=1.e9f;
        if(weight>.0001f||last)
        for(U i=0;i<atlas.glyphs.size();++i){
            auto& g=atlas.glyphs[i];float dev=g.base.xyz.y-density;
            if(std::abs(dev)>band)continue;
            float loss=2.7f*dev*dev;
            if(cfg.mapping==Mapping::Shape){
                float sim=0;for(int k=0;k<12;k++)sim+=mask[k]*g.mask[k];
                loss-=sim*norm*weight;
            }
            loss+=weight*(cfg.mapping==Mapping::Edges?1.7f:.31f)*(sq(g.base.xyz.z-cx)+sq(g.base.w-cy));
            auto shape=g.direction.xyz;
            float match=((shape.y-shape.x)*cos2-2*shape.z*sin2)/(shape.x+shape.y+.035f);
            loss-=match*directionWeight;
            if(last==int(g.base.xyz.x))loss-=.029f*cfg.stability;
            if(loss<score){score=loss;best=i;}
        }
    }
    auto& glyph=atlas.glyphs[best];char ch=char(glyph.base.xyz.x);
    if(!outdoor&&!optical&&!f.tag.x&&avg>0&&avg<.2f&&atlas.alphabet.find('.')!=std::string::npos)ch='.';
    float intensity=cfg.uniformInk?1.f:std::clamp(.04f+.98f*tone/std::max(glyph.base.xyz.y,.08f),.11f,1.f);
    if(outdoor&&!cfg.uniformInk)intensity=std::clamp(tone/std::max(0.908f*density,glyph.base.xyz.y),.045f,1.f);
    if(optical&&!cfg.uniformInk)intensity=std::clamp(tone/std::max(.897f*density,glyph.base.xyz.y),.034f,1.f);
    if((outdoor||optical)&&cfg.uniformInk)return pack(ch,V(1));
    V color(1);
    if(cfg.palette==Palette::Steel)color=mix(V{.51f,.72f,.97f},V{.94f,.98f,1},tone);
    if(cfg.palette==Palette::Amber)color=mix(V{1,.46f,.13f},V{1,.89f,.65f},tone);
    if(cfg.palette==Palette::Physical){
        V value=f.radiance.xyz/std::max(peak(f.radiance.xyz),.0001f);
        color=mix(V(1),V{std::sqrt(value.x),std::sqrt(value.y),std::sqrt(value.z)},.95f);
        if(optical)color=mix(value*V{.85f,.956f,1.f},V(1.f),.21f+.51f*smooth(.51f,.98f,tone));
    }
    if(outdoor&&!cfg.uniformInk){
        float red=f.radiance.xyz.x-f.radiance.xyz.y;
        if(red>.017f)return pack(ch,V{.79f,.14f,.12f}*(.32f+.68f*smooth(.017f,.51f,red)));
        color=V(1);
    }
    return pack(ch,color*intensity);
}
}
