#ifdef ASTRA_HOST
#include "facets.inl"
#endif

// Exactly one delayed ray, never a recursive tree. The optical budget
// counts boundaries on the main leg. Reflection can use up to three more
// queries. An internal reflection stays in the absorbing solid.
struct Leg {
    vec3 origin,dir,energy,absorption;
    float eta;
    uint mask;
    bool wet;
};
OPT_INLINE vec3 shiftOrigin(OPT_READ(OpticalHit) h,vec3 d){
    float scale=max(.00018f,max(abs(h.point.x),max(abs(h.point.y),abs(h.point.z)))*7.5e-7f);
    return h.point+h.face*(dot(d,h.face)<0.f?-scale:scale);
}
OPT_INLINE vec3 cosineSample(vec3 n,uint key){
    vec3 x=tangent(n),y=cross(n,x);
    float angle=randomFloat(key+131u)*6.28318531f,u=randomFloat(key+313u);
    return (x*cos(angle)+y*sin(angle))*sqrt(u)+n*sqrt(1.f-u);
}
OPT_INLINE vec3 displaced(OPT_READ(WaterFrame) w,vec3 p,vec3 d,float t,float footprint,vec3 contact){
    // Refine the optical interface around the finite lake mesh. Limit
    // grazing travel so a correction cannot move behind the eye.
    float dt=0.f;
    for(int j=0;j<2;++j){
        vec3 value=waves(w,p+d*dt,contact,footprint);
        float rate=d.y-value.x*d.x-value.z*d.z;
        if(abs(rate)<.038f)break;
        dt+=(value.y-d.y*dt)/rate;
        dt=max(-t*.88f,min(14.f,max(-14.f,dt)));
    }
    return p+d*dt;
}
#ifdef ASTRA_HOST
template<class Query,class Visible,class Direct>
OPT_INLINE vec3 transport(OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) light,vec3 o,vec3 d,uint seed,
                          OpticalHit& first,uint& rays,uint& secondary,Query opticalHit,Visible visibleAir,Direct extraLight)
#else
vec3 transport(WaterFrame w,OpticalLight light,vec3 o,vec3 d,uint seed,out OpticalHit first,inout uint rays,inout uint secondary)
#endif
{
    bool natural=w.vapour.w>0.f;
    float scale=w.levels.xyz.z;
    vec3 eye=o/scale;
    Leg ray;
    ray.origin=o;ray.dir=d;ray.energy=vec3(1.f);ray.mask=255u;
    ray.absorption=vec3(0.f);ray.eta=1.f;
    ray.wet=natural&&eye.y<datum(w,eye);
    Leg delayed=ray;
    bool saved=false,branched=false;
    first.id=0xffffffffu;
    int steps=int(w.budget.xyz.x);
    if(light.tier==0u)steps=min(steps,2);
    vec3 result=vec3(0.f);
    float travelled=0.f;
    float savedDistance=0.f;
    for(int i=0;i<16;++i){
        if(steps<0||peak(ray.energy)<.009f){
            if(!saved)break;
            ray=delayed;saved=false;branched=true;
            steps=light.tier>1u?2:1;
            travelled=savedDistance;
        }
        OpticalHit h;
        ++rays;
        if(i>0)++secondary;
        // A dry channel must not consume an interface, leave a depth
        // silhouette in the mapper, or occlude the receiver behind it.
        if(natural&&w.budget.w<=0.f)ray.mask&=231u;
        bool hit=opticalHit(ray.origin,ray.dir,ray.mask,h);
        float t=hit?h.t/scale:9200.f;
        vec3 origin=ray.origin/scale;
        float footprint=max(.001f,(travelled+t)*light.cone);
        vec3 q=origin+ray.dir*t;
        vec3 contact=vec3(0.f);
        if(hit&&h.kind==18u){
            contact=nearestSpill(w,q);
            q=displaced(w,q,ray.dir,t,footprint,contact);
            vec3 v=waves(w,q,contact,footprint);
            vec3 n=safeUnit(vec3(-v.x,1.f,-v.z),vec3(0.f,1.f,0.f));
            h.n=ray.wet?-n:n;
            if(dot(h.n,ray.dir)>-.002f)h.n=h.face;
            h.point=q*scale;
            t=length(q-origin);
        }
        if(i==0&&hit)first=h;
        travelled+=t;
        if(ray.eta>1.f){
            vec3 atten=beer(ray.absorption,t);
            vec3 source=light.sky*.176f+light.flux*(.002f+.031f*power4(abs(dot(light.axis,ray.dir))));
            result+=ray.energy*(vec3(1.f)-atten)*source;
            ray.energy*=atten;
        }else if(natural){
            Medium medium;
            if(ray.wet)medium=underwater(w,light,origin,ray.dir,t,i==0);
            else{
#ifdef ASTRA_HOST
                medium=haze(w,light,origin,ray.dir,t,i==0,rays,visibleAir);
#else
                medium=haze(w,light,origin,ray.dir,t,i==0,rays);
#endif
            }
            result+=ray.energy*medium.scatter;
            ray.energy*=medium.through;
        }
        if(!hit){
            result+=ray.energy*(natural?lightWindow(light,ray.dir):light.sky*(.57f+.43f*ray.dir.y));
            steps=-1;
            continue;
        }
        --steps;
        if(peak(ray.energy)<.009f)continue;
        ray.mask=255u;
        float level=datum(w,q);
        float height=q.y-level;
        float access=natural?skylight(w,q,light.axis):1.f;
        float daylight=natural?smoothstep(.19f,.83f,access):1.f;
        float focus=natural?caustic(w,q,light.axis,level,footprint):0.f;
        if(natural&&daylight>.001f&&light.shadows){
            ++rays;
            if(!visibleAir(shiftOrigin(h,light.axis),light.axis,6500.f*scale))daylight*=.187f;
        }
        if(ray.wet){
            daylight*=.57f*exp(-.016f*abs(height));
            access*=.31f+.69f*exp(-.009f*abs(height));
        }
        if(h.kind==17u){
            // Cleavage lamellae are thin reflectors, not a new volume.
            float k=1.f-sat(-dot(ray.dir,h.n));
            float opacity=(.43f+.71f*h.v)*(.053f+.29f*power4(k));
            float flash=highlight(abs(dot(reflect(ray.dir,h.n),light.axis)),.122f);
            result+=ray.energy*h.base*(light.sky+light.flux*(.069f+1.41f*flash*w.optics.xyz.x))*opacity;
            ray.energy*=1.f-opacity;
            ray.origin=shiftOrigin(h,ray.dir);
            continue;
        }
        if(h.kind==19u||h.kind==20u||h.kind==22u){
            float alpha;
            vec3 white=whitewater(h,w,light,q,ray.dir,access,daylight,alpha);
            result+=ray.energy*(white+h.emit)*alpha;
            ray.energy*=1.f-alpha;
            ray.origin=shiftOrigin(h,ray.dir);
            // Thin spindrift (8) may precede a denser curtain (16).
            // Take at most one crossing of each layer, even at a fold.
            ray.mask=h.kind==20u?247u:231u;
            continue;
        }
        bool water=h.kind==18u;
        // The primary sun is integrated with the lithology and medium.
        // Authored lights still use the engine's spatial sampler and BRDF.
        vec3 localLight=extraLight(h,-ray.dir,seed+uint(i)*977u,rays);
        if(!natural)daylight=0.f;
        if(h.trans>0.f||water||h.kind==16u){
            bool leaving=water?ray.wet:h.back;
            float ambientIndex=ray.wet?1.333f:1.f;
            float fromIndex=water?ambientIndex:(leaving?h.ior:ambientIndex);
            float toIndex=water?(leaving?1.f:h.ior):(leaving?ambientIndex:h.ior);
            vec3 n=h.n;
            if(light.spread>0.f&&!water){
                float rough=sq(h.rough)*light.spread;
                n=safeUnit(n+cosineSample(n,seed+uint(i)*197u)*rough,n);
                if(dot(n,ray.dir)>=0.f)n=h.n;
            }
            Interface facet=snell(ray.dir,n,fromIndex,toIndex);
            float trans=water?h.trans:sat(h.trans*w.optics.xyz.y);
            float matte=water?.0f:.051f;
            if(water){
                result+=ray.energy*(localLight+h.emit);
                float foam=impactFoam(w,q,contact);
                vec3 sky=lightWindow(light,facet.reflected);
                // The rough-slope footprint of a distant opening modulates
                // the specular wake as the lake tilts towards it.
                float stripe=0.f;
                for(int j=0;j<6;++j){
                    vec3 aperture=w.openings[j].xyz+light.axis*748.f-q;
                    float angular=w.openings[j].w/max(1.f,length(aperture));
                    if(angular>0.f)stripe+=highlight(dot(safeUnit(aperture,n),facet.reflected),angular*.67f);
                }
                float caustics=focus*(.0003f+.0016f*access);
                float plane=field2(.073f*q.x,.341f*q.z+sin(w.capillary.xyz.y));
                float crest=smoothstep(.016f,.083f,n.z-.52f*n.x);
                float grazing=power4(1.f-sat(abs(dot(ray.dir,n))));
                float breaker=(.14f+.86f*plane)*crest*(.013f+.117f*access)*(.34f+grazing);
                if(!leaving)result+=ray.energy*light.flux*breaker;
                result+=ray.energy*(h.base*(light.sky*.021f+light.flux*caustics)
                      +sky*(.079f*facet.fresnel)+light.flux*(foam*(.118f+.105f*access)+stripe*facet.fresnel*.302f));
                ray.energy*=1.f-.87f*foam;
                if(!leaving)facet.fresnel=sat(facet.fresnel*(1.63f-.63f*facet.fresnel));
            }else if(h.kind==16u){
                vec3 body=geode(h,w,light,q,ray.dir,access,daylight,focus,footprint);
                result+=ray.energy*(body*(leaving?.294f:1.23f)+h.emit+localLight*(1.f-.73f*trans));
                matte=.168f+h.rough*.33f;
            }else{
                result+=ray.energy*(h.emit+(1.f-trans)*(localLight+h.base*(light.sky+light.flux*(.31831f*daylight*sat(dot(n,light.axis))))));
            }
            vec3 split=vec3(facet.fresnel);
            if(!water&&light.tier>0u)split=spectralFresnel(ray.dir,n,fromIndex,toIndex,facet.fresnel);
            vec3 reflected=ray.energy*(split*(1.f-matte));
            uint nextMask=water?251u:255u;
            if(facet.fresnel>=.99999f){
                ray.dir=facet.reflected;ray.energy=reflected;
                ray.origin=shiftOrigin(h,ray.dir);ray.mask=nextMask;
                continue;
            }
            if(!branched&&!saved&&light.tier>0u&&w.budget.xyz.y>.5f&&peak(reflected)>.014f){
                delayed=ray;delayed.origin=shiftOrigin(h,facet.reflected);delayed.dir=facet.reflected;
                delayed.energy=reflected;delayed.mask=nextMask;
                saved=true;savedDistance=travelled;
            }else if(w.budget.xyz.y>.5f)result+=reflected*lightWindow(light,facet.reflected);
            ray.dir=facet.transmitted;
            ray.energy*=trans*(vec3(1.f)-split);
            ray.origin=shiftOrigin(h,ray.dir);
            ray.mask=nextMask;
            if(water){
                if(!leaving)ray.energy*=.53f+.39f*access;
                ray.wet=!ray.wet;
            }else{
                ray.eta=leaving?1.f:h.ior;
                ray.absorption=(vec3(1.f)-h.base)*.034f+vec3(.0018f+.029f*(1.f-trans));
            }
            continue;
        }
        float moist=natural?sat(exp(-abs(height)*.031f)+humid(w,q)):0.f;
        float ao=1.f;
        vec3 other=cosineSample(h.n,seed);
        if(light.occlusion>0.f&&i==0){
            ++rays;
            if(!visibleAir(shiftOrigin(h,other),other,light.occlusion))ao=.296f;
        }
        vec3 lit=localLight;
        if(h.kind==21u)lit+=luminescence(h,w,light,q,ray.dir,access,daylight,focus,ao,footprint);
        else{
            if(natural)lit+=lithic(h,light,q,ray.dir,access,daylight,focus,ao,moist,footprint);
            else lit+=h.base*light.sky*(ao*(1.f-.6f*h.metal)*(.8f+.2f*h.n.y));
            lit+=h.emit;
        }
        result+=ray.energy*lit;
        if(!natural&&h.metal>.12f&&h.rough<.64f&&light.tier>0u&&i==0){
            ray.energy*=h.base*h.metal;
            ray.dir=reflect(ray.dir,h.n);
            ray.origin=shiftOrigin(h,ray.dir);
        }else if(light.tier==2u&&i==0){
            ray.energy*=h.base*.43f;
            ray.dir=other;
            ray.origin=shiftOrigin(h,ray.dir);
        }else steps=-1;
    }
    return result;
}
