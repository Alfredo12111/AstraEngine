// Ray-integrated air, plunge mist and suspension. Only incident light is
// sampled sparsely. Camera attenuation always terminates on actual geometry.
struct OpticalLight {
    vec3 axis,flux,sky;
    float cone,occlusion,spread;
    uint tier;
    bool shadows;
};
struct Medium {
    vec3 through,scatter;
};
OPT_INLINE float skylight(OPT_READ(WaterFrame) w,vec3 q,vec3 sun){
    float key=0.f;
    for(int i=0;i<6;++i){
        float radius=w.openings[i].w;
        if(radius>0.f){
            vec3 v=q-w.openings[i].xyz;
            vec3 offset=v-sun*dot(v,sun);
            key=max(key,sq(radius)/(sq(radius)+dot(offset,offset)));
        }
    }
    return key;
}
OPT_INLINE float humid(OPT_READ(WaterFrame) w,vec3 q){
    float best=0.f;
    for(int i=0;i<10;++i){
        float radius=w.impacts[i].w;
        if(radius<=0.f)continue;
        vec3 d=q-w.impacts[i].xyz;
        d.x-=d.y*.29f;
        d.z-=d.y*.12f;
        d.y*=1.29f;
        float r=dot(d,d)/sq(radius);
        if(r<18.f)best=max(best,1.f/(1.f+.77f*r));
    }
    return best*w.budget.w;
}
// Finite ray tubes through a moving volume of suspended motes. A seed
// belongs to a spatial cell, never to a pixel or the camera.
OPT_INLINE float suspension(OPT_READ(WaterFrame) w,vec3 o,vec3 d,float dist,float cone,bool wet){
    if(w.vapour.xyz.z<=0.f)return 0.f;
    float unitM=wet?2.77f:6.11f;
    float stopAt=min(12.f,dist/unitM);
    vec3 drift=vec3(cos(w.drift.xyz.z),sin(w.drift.w),sin(w.drift.xyz.y));
    vec3 start=o/unitM-drift*.42f;
    float amount=0.f;
    for(int j=0;j<24;++j){
        float t=(float(j)+.5f)*.5f;
        if(t>stopAt+.3f)break;
        vec3 p=start+d*t;
        vec3 cell=vec3(floor(p.x),floor(p.y),floor(p.z));
        uint h=uint(int(cell.x))*6091u+uint(int(cell.y))*17443u+uint(int(cell.z))*92207u;
        float u=randomFloat(h);
        if(u>(wet?.47f:.154f)*w.vapour.xyz.z)continue;
        vec3 centre=cell+vec3(.27f)+vec3(randomFloat(h+128u),randomFloat(h+142u),randomFloat(h+222u))*.46f;
        vec3 rel=centre-start;
        float along=dot(d,rel);
        if(along<.14f||along>stopAt)continue;
        vec3 delta=rel-d*along;
        float radius=(wet?.023f:.012f)+.71f*along*cone;
        float fade=1.f-smoothstep(7.f,12.f,along);
        float weight=sat(1.f-dot(delta,delta)/sq(radius))*fade;
        amount=max(amount,weight*(.23f+.77f*randomFloat(h+9793u)));
    }
    return amount;
}
// A sub-cell drop contributes its projected coverage. Vertical stretch
// approximates motion over the shutter, and actual geometry cuts it off.
OPT_INLINE vec3 seepage(OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) light,vec3 o,vec3 d,float metres){
    if(w.budget.w<=0.f)return vec3(0.f);
    float sum=0.f;
    for(int i=0;i<4;++i){
        float interval=w.springs[i].w;
        if(interval<=0.f)continue;
        vec3 v=w.springs[i].xyz-o;
        if(v.y< -68.f||v.y>188.f||v.x*v.x+v.z*v.z>4624.f)continue;
        float age=w.packets[i].xyz.z;
        float flight=w.packets[i].xyz.y;
        for(int j=1;j<=10;++j){
            float t=flight+age-float(j)*interval;
            if(t<0.f)break;
            vec3 rel=v-vec3(0.f,4.905f*t*t,0.f);
            float hit=dot(rel,d);
            if(hit<.05f||hit>metres)continue;
            float radius=w.packets[i].w;
            float size=radius+hit*light.cone*.64f;
            vec3 off=rel-d*hit;
            off.y*=size/(size+t*.062f);
            float weight=sat(1.f-dot(off,off)/sq(size));
            sum+=weight*sq(radius/size)*smoothstep(0.f,.04f,t);
        }
    }
    return light.flux*(.72f*sum*w.budget.w);
}
OPT_INLINE Medium underwater(OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) light,vec3 o,vec3 d,float metres,bool primary){
    Medium m;
    float sampleD=min(metres*.5f,73.f);
    vec3 q=o+d*sampleD;
    float level=datum(w,q),depth=max(0.f,level-q.y);
    float sky=skylight(w,q,light.axis);
    vec3 ext=vec3(.0101f,.00556f,.0051f)*(.88f+depth*.0028f);
    m.through=beer(ext,metres);
    vec3 tint=vec3(.371f,.597f,.644f)*exp(-.0064f*depth);
    float caustics=caustic(w,q,light.axis,level,sampleD*light.cone);
    float rays=(.23f+sky*.87f)*(.43f+.82f*max(d.y,0.f)+.086f*caustics);
    float column=0.f;
    // Bend the incoming beam toward the vertical on crossing the water
    // surface. Integrate short crepuscular rays in the suspended sediment.
    if(primary){
        float sx=light.axis.x/1.333f,sz=light.axis.z/1.333f;
        vec3 underwaterAxis=vec3(sx,sqrt(1.f-sx*sx-sz*sz),sz);
        float forward=power4(sat(dot(d,underwaterAxis)));
        float span=min(281.f,metres);
        int count=light.tier==0u?5:11;
        for(int i=0;i<count;++i){
            float u=(float(i)+.5f)/float(count);
            vec3 r=o+d*(span*u);
            float below=max(0.f,level-r.y);
            vec3 surface=r+underwaterAxis*(below/underwaterAxis.y);
            float key=skylight(w,surface,light.axis);
            if(key<.009f)continue;
            float bank=caustic(w,r,underwaterAxis,level,u*span*light.cone);
            float flake=field3(r*.016f);
            float streak=field2(surface.x*.071f+.16f*sin(w.swell.xyz.x),surface.z*.054f+.21f*cos(w.swell.xyz.y));
            float shafts=power4(streak)*(.73f+5.17f*forward)*sq(key);
            column+=((.17f+.32f*key)*min(2.f,bank)+shafts*3.21f)*(.45f+.64f*flake)*exp(-below*.007f)/float(count);
        }
    }
    m.scatter=(vec3(1.f)-m.through)*tint*(light.sky*.41f+light.flux*(.038f*rays+.092f*column));
    if(primary)m.scatter+=tint*(.241f*suspension(w,o,d,metres,light.cone,true)*(.43f+sky));
    return m;
}
// Integrate the narrow core around the closest approach to each light
// axis. This avoids regularly spaced "slices" when a long view has only
// a few density samples. The soft body still follows the volume march.
#ifdef ASTRA_HOST
template<class Visible>
OPT_INLINE vec3 lightShafts(OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) light,vec3 o,vec3 d,float reach,vec3 drift,float fog,bool primary,uint& rays,Visible visibleAir)
#else
vec3 lightShafts(WaterFrame w,OpticalLight light,vec3 o,vec3 d,float reach,vec3 drift,float fog,bool primary,inout uint rays)
#endif
{
    vec3 lightSum=vec3(0.f);
    vec3 tangentRay=d-light.axis*dot(d,light.axis);
    float speed=sqrt(max(.0025f,dot(tangentRay,tangentRay)));
    for(int j=0;j<6;++j){
        float r=w.openings[j].w;
        if(r<.01f)continue;
        vec3 v=o-w.openings[j].xyz;
        vec3 offset=v-light.axis*dot(v,light.axis);
        float mid=-dot(offset,tangentRay)/sq(speed);
        float a=max(0.f,mid-1.11f*r/speed);
        float b=min(reach,mid+1.11f*r/speed);
        if(a>=b)continue;
        float t=min(b,max(a,mid));
        vec3 lateral=offset+tangentRay*t;
        float dist2=dot(lateral,lateral)/sq(r);
        if(dist2>1.38f)continue;
        vec3 at=o+d*t;
        float viewLength=min(b-a,1.22f*r);
        float bottom=1.f-smoothstep(555.f,1780.f,-at.y);
        float open=1.f;
        if(light.shadows&&primary){
            ++rays;
            open=visibleAir(at*w.levels.xyz.z,light.axis,5910.f*w.levels.xyz.z)?1.f:.42f;
        }
        vec3 aligned=lateral*vec3(.021f,.017f,.004f)+drift*.17f;
        float flutes=field3(aligned);
        float detail=field3(aligned*3.78f);
        float pattern=(.36f+1.64f*sq(flutes))*(.29f+detail*1.19f);
        float hazeLevel=field3(at*.006f+drift);
        float column=exp(-2.21f*dist2)*min(1.f,viewLength*fog*5.7f);
        float forward=power4(sat(dot(d,light.axis)));
        float transmission=exp(-t*fog*1.16f);
        float scale=.143f+.297f*forward;
        lightSum+=light.flux*(scale*pattern*column*(.62f+.51f*hazeLevel)*open*bottom*transmission);
    }
    return lightSum;
}
#ifdef ASTRA_HOST
template<class Visible>
OPT_INLINE Medium haze(OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) light,vec3 o,vec3 d,float metres,bool primary,uint& rays,Visible visibleAir)
#else
Medium haze(WaterFrame w,OpticalLight light,vec3 o,vec3 d,float metres,bool primary,inout uint rays)
#endif
{
    Medium m;m.through=vec3(1.f);m.scatter=vec3(0.f);
    if(primary)m.scatter=seepage(w,light,o,d,metres);
    if(metres<.04f||w.vapour.xyz.x<=0.f)return m;
    float reach=min(metres,4.4f*w.vapour.xyz.y);
    int steps=primary?int(w.vapour.w):max(2,int(.33f*w.vapour.w));
    if(light.tier==0u)steps=max(2,steps/2);
    steps=min(steps,3+int(reach*.024f));
    float stride=reach/float(steps);
    float fog=w.vapour.xyz.x/w.vapour.xyz.y;
    float toward=sat(dot(d,light.axis));
    float scatter=.106f+.12f*power4(toward)+.217f*power8(toward);
    vec3 drift=vec3(sin(w.drift.xyz.x),cos(w.drift.xyz.y)*.317f,sin(w.drift.xyz.y))*1.417f;
    float shadow=1.f;
#ifdef ASTRA_HOST
    m.scatter+=lightShafts(w,light,o,d,reach,drift,fog,primary,rays,visibleAir);
#else
    m.scatter+=lightShafts(w,light,o,d,reach,drift,fog,primary,rays);
#endif
    for(int i=0;i<steps;++i){
        vec3 q=o+d*((float(i)+.5f)*stride);
        float key=skylight(w,q,light.axis);
        float level=datum(w,q);
        float h=abs(q.y-level);
        float density=field3(q*vec3(.0036f,.0096f,.0033f)+drift);
        float cloud=1.f-smoothstep(4.f,97.f+59.f*density,h);
        float plume=humid(w,q);
        // Roll spray away from the pool, with slower dense pockets
        // and a finer entrained component. Keep the plume translucent.
        float aerosol=0.f;
        if(plume>.003f){
            vec3 puff=vec3(cos(w.stream.w),sin(w.stream.w),sin(w.stream.w+.47f));
            vec3 cell=q*vec3(.027f,.047f,.029f)+1.11f*drift;
            float fold=field3(cell*.77f+puff*.41f);
            float eddy=field3(cell+vec3(1.41f*fold)+.86f*puff);
            float fibre=field3(cell*3.7f+puff*1.71f+vec3(eddy));
            float billow=smoothstep(.19f,.83f,.41f*fold+.32f*eddy+.27f*fibre);
            aerosol=plume*(.17f+2.21f*sq(billow));
        }
        float fogBank=cloud*sq(density)*3.01f;
        float tauM=(.66f+.41f*density+fogBank+9.76f*aerosol)*fog*stride;
        float opacity=1.f-exp(-tauM);
        float core=smoothstep(.35f,.86f,key);
        if(core>.009f&&light.shadows&&primary){
            ++rays;
            shadow=visibleAir(q*w.levels.xyz.z,light.axis,5810.f*w.levels.xyz.z)?1.f:.49f;
        }
        vec3 axis=q-light.axis*dot(q,light.axis);
        float bands=field3(axis*.024f+.68f*drift);
        float cut=power4(core)*(.051f+1.38f*sq(bands))*shadow;
        float shaft=cut*(.73f+.58f*density);
        float upper=smoothstep(103.f,791.f,q.y);
        float screen=field3(q*vec3(.0017f,.0031f,.0021f)+drift*.21f);
        float halo=(.23f+.91f*sq(screen))*sq(key)*upper;
        vec3 source=light.sky*(.081f+.169f*density+.19f*cloud);
        source+=light.flux*(.016f*key+scatter*shaft+.119f*aerosol+.009f*fogBank);
        source+=light.flux*vec3(.93f,.942f,.862f)*(halo*.471f);
        m.scatter+=m.through*source*opacity;
        m.through*=1.f-opacity;
    }
    if(primary)m.scatter+=light.sky*(1.82f*suspension(w,o,d,metres,light.cone,false));
    return m;
}
