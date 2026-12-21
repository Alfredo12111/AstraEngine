// Surface closures shared by the reference renderer and the hardware
// query path. OpticalHit keeps the unperturbed face for ray offsets.
struct OpticalHit {
    vec3 point,n,face,local,base,emit;
    float rough,metal,ior,trans,u,v,t;
    uint kind,id,mat;
    bool back;
};
struct Interface {
    vec3 transmitted,reflected;
    float fresnel;
};
OPT_INLINE Interface snell(vec3 d,vec3 n,float fromIndex,float toIndex){
    Interface result;
    float eta=fromIndex/toIndex;
    float c=sat(-dot(n,d));
    float k=1.f-eta*eta*max(0.f,1.f-c*c);
    result.reflected=reflect(d,n);
    result.transmitted=vec3(0.f);result.fresnel=1.f;
    if(k>0.f){
        float outCos=sqrt(k);
        result.transmitted=d*eta+n*(eta*c-outCos);
        // Average the s and p polarizations. Reflection approaches unity
        // continuously at the critical angle of an internal interface.
        float s=(fromIndex*c-toIndex*outCos)/max(.00001f,fromIndex*c+toIndex*outCos);
        float p=(fromIndex*outCos-toIndex*c)/max(.00001f,fromIndex*outCos+toIndex*c);
        result.fresnel=sat(.5f*(s*s+p*p));
    }
    return result;
}
// First-order dispersion around the green ray. Cauchy-like index
// variation across the visible band changes critical angles and energy
// per channel without spawning three path trees or adding chroma noise.
OPT_INLINE vec3 spectralFresnel(vec3 d,vec3 n,float incident,float outgoing,float green){
    if(green>.99999f||abs(incident-outgoing)<.001f)return vec3(green);
    float di=(incident-1.f)*.0082f,dt=(outgoing-1.f)*.0082f;
    Interface red=snell(d,n,incident-di,outgoing-dt);
    Interface blue=snell(d,n,incident+di,outgoing+dt);
    return vec3(red.fresnel,green,blue.fresnel);
}
OPT_INLINE float highlight(float cosine,float width){
    float a=sq(width);
    return sq(a/(a+max(0.f,1.f-cosine)));
}
OPT_INLINE vec3 lightWindow(OPT_READ(OpticalLight) light,vec3 d){
    float key=highlight(dot(d,light.axis),.087f);
    float sheen=power8(sat(d.y));
    return light.sky*(.17f+.65f*sheen)+light.flux*(.17f*sheen+.88f*key);
}
OPT_INLINE vec3 geode(OPT_READ(OpticalHit) h,OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) l,
                      vec3 q,vec3 d,float access,float daylight,float focus,float footprint){
    vec3 n=h.n,refl=reflect(d,n);
    float nv=sat(-dot(n,d));
    float facing=sat(dot(n,l.axis));
    float through=sat(-dot(n,l.axis));
    float path=abs(dot(l.axis,refl));
    float lightKey=.32f+.68f*access;
    float haze=1.f-h.trans;
    float line=1.f-smoothstep(.04f,.94f,h.u);
    vec3 p=h.local;
    float grain=field3(p*vec3(3.9f,4.7f,7.1f)+vec3(1.031f)*randomFloat(h.id));
    float zone=fract((p.z+.042f*p.x-.055f*p.y+.019f*grain)*27.4f);
    float cleavage=1.f-smoothstep(.002f,.106f,abs(zone-.5f));
    float threads=field3(p*vec3(72.f,69.f,2.2f));
    float frost=smoothstep(.47f,.84f,grain+.119f*threads);
    float core=.57f+.64f*grain+.17f*threads;
    float band=(.26f*cleavage+.39f*frost)*(1.f-smoothstep(2.f,16.f,footprint));
    float grazing=power4(1.f-nv);
    // Anisotropic return from parallel growth channels. Incident energy
    // preferentially escapes along the cleaved surface and at terminations.
    float azimuth=sat(.5f+.5f*dot(n,vec3(-.81f,.42f,.41f)));
    float pane=.051f+2.21f*power4(azimuth)+.57f*sq(through);
    float shafts=.095f+.54f*power4(path)+.65f*sat(n.y);
    float strength=pane*shafts*(.29f+.71f*lightKey);
    float stria=smoothstep(.51f,.88f,threads);
    float cut=.29f+.56f*frost+.53f*stria;
    float chipped=power4(line)*(.067f+.207f*azimuth)*(.5f+.5f*grain);
    float cloud=(.054f+.187f*haze+.123f*band)*core;
    vec3 body=h.base*(l.sky*((.04f+.18f*strength)*core)+l.flux*(cloud*strength*cut+chipped+.012f*focus));
    body+=l.flux*h.base*((.052f+.149f*haze)*facing*daylight+.069f*grazing*lightKey);
    body+=l.flux*(.032f*power8(stria)*(.36f+strength)+.01f*cleavage*lightKey);
    // A second virtual illuminant is the ceiling aperture reflected in
    // the lake directly below this facet. A moving slope sweeps its narrow
    // highlight over appropriately oriented faces and cleavage edges.
    vec3 ripple=waves(w,q,vec3(0.f),max(.4f,footprint));
    vec3 waterN=safeUnit(vec3(-ripple.x,1.f,-ripple.z),vec3(0.f,1.f,0.f));
    vec3 reflectedKey=reflect(l.axis,waterN);
    float glint=highlight(dot(refl,reflectedKey),.034f+h.rough*.21f);
    float spec=highlight(dot(refl,l.axis),.039f+h.rough*.37f);
    float mirror=highlight(dot(refl,vec3(0.f,1.f,0.f)),.178f);
    float narrow=highlight(dot(refl,reflectedKey),.013f+.079f*h.rough);
    float sparkle=(glint*.69f+narrow*4.12f)*exp(-abs(q.y-datum(w,q))*.006f);
    sparkle+=spec*(.197f+.97f*daylight+line)+mirror*.147f;
    body+=l.flux*(w.optics.xyz.x*lightKey*sparkle*(.59f+.41f*threads));
    return body;
}
OPT_INLINE vec3 erosion(OPT_READ(OpticalHit) h,vec3 q,float footprint,float moist){
    vec3 p=q*vec3(.063f,.141f,.063f);
    float bed=q.y+.066f*q.x-.092f*q.z+12.f*field3(q*.006f)+1.91f*field3(q*.041f);
    float fault=field3(p*vec3(.32f,.06f,.32f));
    float fold=field3(p*.23f);
    float fine=1.f-smoothstep(1.07f,11.f,footprint);
    float chip=field3(p*1.38f);
    float layer=field3(vec3(.016f*q.x,bed*.113f,.012f*q.z));
    float seam=1.f-smoothstep(.01f,.112f,abs(fract(bed*.121f+.051f*chip)-.5f));
    float crack=1.f-smoothstep(.01f,.081f,abs(fault-.44f));
    float tooth=fine*(field3(p*6.1f)-.46f);
    float calcite=field3(p*vec3(2.7f,.81f,2.7f));
    float weather=1.f-.49f*crack-.31f*seam+.24f*tooth;
    float veins=power4(sat(1.f-abs(calcite-.327f)*13.f))*(.63f+.37f*fine);
    // Short fracture sets and grains are band-limited independently
    // from the broad beds. A close inspection resolves several scales.
    float close=1.f-smoothstep(.2f,3.33f,footprint);
    if(close>.001f){
        vec3 local=p*vec3(12.f,21.f,12.f);
        float pit=field3(local+vec3(.71f)*tooth);
        float calc=field3(local*2.67f);
        float micro=field3(local*8.3f);
        float split=1.f-smoothstep(.016f,.068f,abs(pit+.19f*calc-.518f));
        weather*=mix(1.f,.56f+.682f*calc+.29f*micro-.38f*split,close);
        veins*=.3f+.76f*pit;
        if(footprint<.051f){
            vec3 spot=q*vec3(13.f,43.f,15.f);
            float cut=field3(spot+vec3(1.17f*micro));
            float grit=field3(spot*3.7f+.7f*vec3(cut));
            float dust=field3(spot*11.3f);
            float etch=1.f-smoothstep(.004f,.071f,abs(cut-.51f));
            float grain=.141f+1.08f*grit+.49f*dust+.24f*cut-.31f*etch;
            weather*=mix(1.f,grain,1.f-smoothstep(.003f,.051f,footprint));
        }
    }
    vec3 diffuse=h.base*(.073f+.78f*layer+.44f*fold+.49f*chip)*weather;
    diffuse+=vec3(.178f,.194f,.181f)*(veins*(.31f+.69f*fold));
    if(h.kind==15u){
        float run=field3(vec3(p.x*4.1f,p.y*.39f,p.z*4.13f));
        diffuse=mix(diffuse,h.base*(.46f+run),.46f);
    }
    return diffuse*(1.f-.34f*moist);
}
OPT_INLINE vec3 lithic(OPT_READ(OpticalHit) h,OPT_READ(OpticalLight) l,vec3 q,vec3 d,float access,
                       float daylight,float focus,float occlusion,float moist,float footprint){
    vec3 base=(h.kind==14u||h.kind==15u)?erosion(h,q,footprint,moist):h.base;
    vec3 n=h.n;
    float facing=sat(dot(n,l.axis));
    float angle=.5f+.5f*n.y;
    float back=power4(1.f-sat(-dot(d,n)));
    float side=.82f+.55f*n.x+.18f*n.z;
    float env=(.23f+1.69f*angle)*(.82f+1.66f*access)*max(.17f,side)*occlusion;
    float wrap=sat(.24f+.78f*facing+.26f*back);
    float shelf=field3(q*vec3(.0084f,.015f,.0074f));
    float lamina=field3(q*vec3(.031f,.087f,.031f));
    float glade=.24f+.91f*smoothstep(.21f,.87f,shelf);
    vec3 bounce=l.sky*(env*(.41f+.61f*glade))+l.flux*((.006f+.031f*access)*sat(-n.y+.33f)*moist);
    bounce+=vec3(.63f,.83f,.95f)*l.flux*((.197f+.26f*access)*power4(wrap)*glade*(.18f+lamina)*occlusion);
    float damp=sat(moist+.49f*(1.f-h.rough));
    float width=.036f+.23f*sq(h.rough)*(1.f-.88f*damp);
    float shine=highlight(dot(reflect(d,n),l.axis),width);
    float direct=daylight*(facing*.31831f);
    float vein=smoothstep(.69f,.92f,lamina)*(.22f+.78f*glade);
    float sheen=(.016f+.31f*damp)*shine*daylight+(.016f+.079f*access)*back*damp;
    sheen+=.068f*damp*vein*(.17f+.83f*facing);
    float shimmer=focus*(.085f+.147f*access)*(.37f+.63f*occlusion);
    float rim=power4(sat(.73f+.34f*n.x-.31f*n.z))*back;
    sheen+=rim*(.027f+.107f*access)*(.36f+glade)*(.27f+.86f*lamina);
    bounce+=vec3(.69f,.82f,.86f)*l.flux*(.29f*sq(access)*(.12f+wrap)*glade);
    return base*(bounce+l.flux*(direct+shimmer))+l.flux*sheen;
}
// The pleats share the azimuth and radial coordinate of the cap mesh.
// Thin edges scatter skylight. Light made inside the cap reaches the
// underside between the gills, even when the daylight is occluded.
OPT_INLINE vec3 luminescence(OPT_READ(OpticalHit) h,OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) l,
                            vec3 q,vec3 d,float access,float daylight,float focus,float ao,float footprint){
    float radius=sat(h.v);
    float facing=sat(.54f+.49f*h.n.y);
    float border=smoothstep(.87f,.995f,radius);
    float detail=(1.f-smoothstep(.005f,.033f,footprint))*smoothstep(.09f,.57f,radius);
    float veins=.5f+.5f*cos(23.f*h.u+.3f*radius);
    float ridge=mix(.31f,sq(veins),detail);
    float ring=.5f+.5f*sin(radius*27.f+.73f*sin(7.f*h.u)+.41f*veins);
    float tissue=field3(q*39.f);
    float grazing=power4(1.f-sat(-dot(h.n,d)));
    float diffuse=sat(.17f+.78f*dot(h.n,l.axis));
    float wet=highlight(dot(reflect(d,h.n),l.axis),.099f);
    float pleat=.39f+.23f*tissue+.32f*ridge+.12f*ring;
    float thin=.23f+.43f*border+.31f*radius;
    vec3 sky=l.sky*(.57f+.89f*facing+.27f*h.n.x);
    float veil=.029f*sat(focus)*access+.013f*access+.089f*daylight*diffuse;
    vec3 body=h.base*(sky+l.flux*veil)*(pleat*ao);
    body+=l.flux*(.022f*wet*daylight+.006f*grazing+.004f*border);
    float pulse=.89f+.11f*cos(w.drift.w+dot(q,vec3(.13f,.72f,.31f)));
    float ribs=.11f+.58f*ridge+.21f*tissue+.1f*ring;
    float glow=thin*ribs*(1.29f-.56f*facing)+border*(.31f+.33f*tissue);
    return body+h.emit*(pulse*glow*w.budget.xyz.z);
}
// Time of flight, not world Y, transports ridges. The intervals between
// ridges lengthen as water accelerates. Flow also controls breakup.
OPT_INLINE vec3 whitewater(OPT_READ(OpticalHit) h,OPT_READ(WaterFrame) w,OPT_READ(OpticalLight) l,
                          vec3 q,vec3 d,float access,float daylight,OPT_WRITE(float) opacity){
    float lane=h.u,flight=h.v;
    vec3 phase=w.stream.xyz;
    float k=flight*1.803274f-phase.x;
    float waves1=flight*4.606191f-phase.y;
    float waves2=flight*7.49584f-phase.z;
    // Crosswind grows after detachment. Each packet has a correlated
    // head and a windward fringe, only the smaller ripples run faster.
    float fall=smoothstep(.36f,8.3f,flight);
    float gust=field3(vec3(lane*.037f+.16f*flight,sin(k)*.62f,cos(k)*.62f));
    float roll=field2(lane*.081f+.072f*flight,.78f*cos(k)+.174f*flight);
    lane+=fall*((gust-.5f)*9.2f+(roll-.5f)*4.3f+1.53f*sin(k+.13f*lane));
    float shred=field2(lane*.41f+sin(k)*.4f,flight*.086f+sin(k+.31f*flight)*.15f);
    float breakUp=field3(vec3(lane*.074f,sin(k),cos(k)));
    float streak=field2(lane*1.34f+.38f*sin(.19f*lane+waves1),cos(k)*.29f);
    float glint=.5f+.5f*sin(waves2+11.f*streak+2.f*breakUp);
    float pulse=.5f+.5f*sin(waves1+shred*9.f);
    float curl=sq(.27f+.69f*streak+.42f*breakUp+.23f*pulse);
    float strand=field2(lane*.089f+.119f*sin(waves1),flight*.081f+.23f*cos(k));
    float knots=field2(lane*.037f+.084f*flight,cos(k)*.92f);
    float down=field3(vec3(lane*.132f,sin(waves1)+.73f*sin(k),cos(waves1)+.71f*cos(k)));
    float spray=smoothstep(1.f,6.4f,flight);
    float fingers=field3(vec3(.088f*lane,.24f*flight+.56f*sin(k),.24f*cos(k)));
    float lace=smoothstep(.24f,.83f,.37f*strand+.27f*knots+.25f*shred+.113f*pulse+.27f*fingers);
    float thickness=(.23f+.39f*shred+.29f*streak+.2f*pulse)*(.11f+.96f*lace)*mix(1.f,.16f+1.64f*down,spray);
    float heave=field3(vec3(.069f*lane,sin(k+roll)*1.39f,cos(k+roll)*1.39f));
    float swash=smoothstep(.17f,.78f,.39f*gust+.22f*fingers+.39f*heave);
    thickness*=mix(1.16f,.13f+2.08f*swash,fall);
    float incidence=.46f+.54f*abs(dot(h.n,l.axis));
    float back=power4(1.f-sat(abs(dot(h.n,d))));
    float aerated=(.067f+.43f*curl+.12f*shred+.151f*glint)*(.16f+.93f*lace+.26f*back);
    aerated*=mix(.91f,1.31f,spray)*(.54f+.93f*fingers);
    opacity=sat((1.33f-h.trans)*thickness*w.budget.w);
    if(h.kind==20u){
        float thread=smoothstep(.24f,.69f,.61f*breakUp+.24f*glint+.39f*swash);
        opacity=sat(opacity*thread*mix(.67f,1.14f,fall));
        aerated*=1.54f;
    }else if(h.kind==19u){
        opacity=mix(opacity,opacity*(.21f+.77f*swash),fall);
        aerated*=.8f+.55f*heave;
    }
    if(h.kind==22u){
        // Fluvial surface in the source channel. Streaks remain in
        // stream coordinates while slopes break up the sky reflection.
        vec3 c=nearestSpill(w,q);
        vec3 slope=waves(w,q,c,.27f);
        vec3 n=safeUnit(h.n-vec3(slope.x,0.f,slope.z)*2.91f,h.n);
        float shine=highlight(dot(reflect(d,n),l.axis),.121f);
        float trough=field2(.57f*lane+sin(k),.22f*flight+.53f*cos(waves1));
        float ridge=field3(vec3(.187f*lane+.82f*roll,.46f*flight+sin(waves1),cos(waves1)));
        float crest=field2(.38f*lane+1.32f*sin(k),flight*.25f+cos(k)*.84f);
        float wash=power4(sat(.31f*trough+.31f*curl+.27f*lace+.19f*ridge));
        wash*=.29f+.77f*crest;
        float foam=impactFoam(w,q,c);
        float grazing=power4(1.f-sat(abs(dot(n,d))));
        float eddy=smoothstep(.42f,.86f,ridge+.29f*glint)*power4(crest);
        float phaseLight=.069f+.241f*access+.281f*daylight;
        vec3 body=h.base*(l.sky*(.41f+.74f*grazing)+l.flux*(.043f*trough*phaseLight));
        vec3 surface=l.flux*(shine*.283f+grazing*(.019f+.039f*crest)+.008f*glint+.139f*eddy);
        opacity=sat((.24f+.57f*opacity+.16f*wash+.21f*foam)*w.budget.w);
        return body+surface+l.flux*(phaseLight*(.42f*wash+.57f*foam));
    }
    float light=(.204f+.241f*access+.376f*daylight)*incidence;
    light*=mix(1.f,.58f+.93f*swash,fall);
    vec3 result=h.base*(l.flux*(light*aerated)+l.sky*.79f);
    return result+l.flux*(.012f*glint+.009f*humid(w,q));
}
