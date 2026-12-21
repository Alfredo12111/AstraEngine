// One outdoor kernel for C++20 and GLSL 4.60. No noise textures, imagery,
// screen-space masks or scene IDs. Distances here are always metres.
#ifdef ASTRA_HOST
#define RT_INLINE inline
#else
#define RT_INLINE
#endif
RT_INLINE float field2(float x,float z){
    int i=int(floor(x)),j=int(floor(z));
    uint h=uint(i)*0x87432f31u+uint(j)*0x2129ce49u;
    float a=fract(x),b=fract(z);a=a*a*(3.f-2.f*a);b=b*b*(3.f-2.f*b);
    return mix(mix(randomFloat(h),randomFloat(h+0x87432f31u),a),
               mix(randomFloat(h+0x2129ce49u),randomFloat(h+0xa86cfd7au),a),b);
}
RT_INLINE float field3(vec3 q){
    int i=int(floor(q.x)),j=int(floor(q.y)),k=int(floor(q.z));
    uint x=0xe330ee39u,y=0xc2b2ae35u,z=0x27d4eb2fu;
    uint h=uint(i)*x+uint(j)*y+uint(k)*z;
    float a=fract(q.x),b=fract(q.y),c=fract(q.z);
    a=a*a*(3.f-2.f*a);b=b*b*(3.f-2.f*b);c=c*c*(3.f-2.f*c);
    return mix(mix(mix(randomFloat(h),randomFloat(h+x),a),mix(randomFloat(h+y),randomFloat(h+y+x),a),b),
               mix(mix(randomFloat(h+z),randomFloat(h+z+x),a),mix(randomFloat(h+z+y),randomFloat(h+z+y+x),a),b),c);
}
// Shared low frequency terrain for the height field and the density integral.
// Leave amplitude zero for sites with a flat datum or authored ground.
RT_INLINE float relief(float x,float z,vec3 terrain){
    if(terrain.x<=0.f)return 0.f;
    float a=x/terrain.y,b=z/terrain.y;
    float h=field2(a+7.26f,b+9.14f)+.48f*field2(2.63f*a-1.43f*b,1.43f*a+2.63f*b);
    float r=x*x+z*z;
    return terrain.x*(h-.542f)*smoothstep(terrain.z*terrain.z,5.f*terrain.z*terrain.z,r);
}
RT_INLINE vec3 windPath(Air a){return vec3(a.weather.xyz.z,0.f,a.weather.w);}
RT_INLINE vec3 iceFinish(vec3 base,vec3 n,vec3 local,vec3 point,uint id,uint kind){
    if(kind==0u||kind==10u)return base;
    vec3 q=local+vec3(151.f,86.f,237.f)*randomFloat(id*23131u);
    float tooth=field3(q*5.86f);
    float broad=field3(q*.43f),facet=field3(q*1.73f);
    float ice=(.44f*broad+.23f*tooth+.33f*facet);
    float slope=n.y-.079f*n.x;
    float cover=smoothstep(.33f,.93f,slope+.73f*(ice-.5f));
    float run=field3(vec3(q.x*2.83f,q.y*.31f,q.z*2.83f));
    float mark=1.f;
    if(kind==1u||kind==2u||kind==3u){
        // Windward rime and dark, chipped primer on exposed iron.
        float rust=smoothstep(.54f,.75f,.49f*run+.29f*broad+.22f*tooth);
        float patina=kind==2u?.27f:kind==1u?.57f:.82f;
        mark=(.88f+.26f*ice)*(1.f-rust*patina);
        cover*=kind==2u?.39f:.92f;
    }else if(kind==4u||kind==11u){
        float wet=smoothstep(.48f,.79f,.5f*run+.26f*tooth+.24f*facet);
        float course=fract(q.y*.41f+.018f*tooth);
        float joint=kind==4u?.22f*(1.f-smoothstep(0.f,.021f,course)):0.f;
        mark=(.72f+.52f*broad+.13f*tooth)*(1.f-.49f*wet-joint);
        mark*=.61f+.39f*smoothstep(-.3f,2.4f,point.y+ice*.6f);
        cover*=kind==11u?.54f:.83f;
    }else if(kind==5u){
        float ripple=field2(q.x*1.15f+.85f*facet,q.z*3.9f+.9f*broad);
        mark=.756f+.292f*ice+.126f*ripple;
        cover=0.f;
    }else if(kind==13u){
        // Blend fresh snow, blown patches and exposed soil in world space.
        // The ageing boundary does not follow the ground mesh tessellation.
        float lobe=field2(point.x*.032f+9.f,point.z*.021f);
        float patchY=field2(point.x*.099f+.67f*lobe,point.z*.158f+facet*.48f);
        float crust=smoothstep(.18f,.63f,.53f*lobe+.47f*patchY);
        float hollow=smoothstep(.13f,.91f,field2(point.x*.0057f,point.z*.0048f));
        float bare=smoothstep(.61f,.819f,.31f*facet+.24f*patchY+.45f*lobe);
        float roll=field2(point.x*.27f+.2f*facet,point.z*1.74f+.76f*broad);
        float glaze=.56f+.281f*crust+.119f*roll+.091f*tooth;
        mark=glaze*(1.f-.63f*bare)*(.893f+.16f*hollow);
        cover=0.f;
    }else if(kind==6u){
        mark=.865f+.245f*tooth;cover*=.85f;
    }else if(kind==7u){
        mark=.61f+.84f*facet;
        mark*=1.f-.72f*smoothstep(.6f,.8f,field3(vec3(q.x*1.54f,q.y*12.5f,q.z*1.54f)));
        cover*=.61f;
    }else if(kind==8u){
        mark=.47f+.86f*ice;cover*=.29f*smoothstep(.36f,.68f,ice);
    }else if(kind==9u){
        mark=.63f+.31f*broad+.49f*tooth;cover*=smoothstep(.48f,.81f,ice)*.56f;
    }else{
        mark=1.3f-.65f*run;cover*=.12f;
    }
    return mix(base*mark,vec3(.64f+.226f*tooth),sat(cover));
}
// Diffuse return from the surrounding snowfield in the interactive
// integrator. Use projected lower-hemisphere solid angle and keep the
// ambient visibility test. In the path integrator the bounce is traced.
RT_INLINE float diffuseReturn(Air a,vec3 n,vec3 p){
    float ground=.5f-.5f*n.y;
    float basin=field2(.018f*p.x/a.light.w,.018f*p.z/a.light.w);
    return 1.f+ground*(1.29f+.74f*basin);
}
// Directional high deck with a half-hidden sun and an unbroken stratiform
// overcast. The lower scud is a separate participating volume.
RT_INLINE float ceilingLight(Air a,vec3 eye,vec3 dir){
    vec3 wind=windPath(a);
    float u=max(.105f,dir.y);
    float h=a.weather.xyz.y*2.3f;
    vec3 p=eye+dir*(max(24.f,h-eye.y)/u)-wind*3.05f;
    float x=p.x*.0018f,z=p.z*.0018f;
    float banks=field2(x,z*1.36f);
    float roll=field2(x*1.85f-z*1.42f+.71f*banks,x*.69f+z*3.7f+.67f*banks);
    float clumps=field2(x*5.4f+.85f*roll,z*12.7f-.86f*banks);
    float scum=field2(x*18.08f-.43f*clumps,z*31.2f+.65f*roll);
    float density=.5f*banks+.28f*roll+.159f*clumps+.061f*scum;
    float glow=sat(.5f+.5f*dot(dir,a.light.xyz));
    float ambient=.046f+.41f*(1.f-smoothstep(.17f,.795f,density))+.21f*sq(sq(glow));
    return mix(.46f+.1f*glow,ambient*(1.f-.41f*sat(dir.y)),smoothstep(0.f,.29f,dir.y));
}
RT_INLINE float scud(Air a,vec3 samplePos){
    float base=a.weather.xyz.y;
    float y=(samplePos.y-base)/126.f;
    float deck=smoothstep(-.39f,.21f,y)*(1.f-smoothstep(.92f,1.57f,y));
    vec3 p=(samplePos-windPath(a)*2.4f)*vec3(.0063f,.012f,.008f);
    float roll=field3(p);
    return deck*smoothstep(.312f,.731f,.61f*roll+.26f*field3(p*2.42f)+.13f*field3(p*5.38f));
}

// Wind-advected particles in a metric lattice, integrated before glyph
// selection. Traverse every crossed cell. The maximum kernel fits within
// the jitter margin so a turn or a change of major axis never drops a flake.
RT_INLINE float flurry(Air a,vec3 eye,vec3 dir,float limit,float spread,float cell,float speed,uint salt,
                       float descent,uint layers,float gust){
    vec3 scroll=windPath(a)*(.58f+.34f*speed)-vec3(0.f,descent*cell,0.f);
    vec3 o=(eye-scroll)/cell;
    float angle=salt==1u?.77f:-.58f;
    float sn=sin(angle),cs=cos(angle);
    o=vec3(cs*o.x+sn*o.z,o.y,cs*o.z-sn*o.x);
    vec3 ray=vec3(cs*dir.x+sn*dir.z,dir.y,cs*dir.z-sn*dir.x);
    vec3 tile=vec3(floor(o.x),floor(o.y),floor(o.z));
    vec3 stepDir=vec3(ray.x<0.f?-1.f:1.f,ray.y<0.f?-1.f:1.f,ray.z<0.f?-1.f:1.f);
    vec3 stride=vec3(1.f/max(.000001f,abs(ray.x)),1.f/max(.000001f,abs(ray.y)),1.f/max(.000001f,abs(ray.z)));
    vec3 edge=(tile+vec3(.5f)-o)*stepDir*stride+stride*.5f;
    float maxD=min(limit/cell,17.f);
    float glow=0.f;
    // At most 1 + 3 + sqrt(3) * 17 visited cells.
    for(int k=0;k<34;++k){
        uint ix=uint(int(tile.x)),iy=uint(int(tile.y)+16777216)%layers,iz=uint(int(tile.z));
        uint key=hash32(ix*0xeb317c03u+iy*0x97de2049u+iz*0x9943fe5du+salt*12319u);
        if(float(key>>24u)<=min(255.f,123.f*a.medium.xyz.y)){
            vec3 jitter=vec3(float(key&255u),float((key>>8u)&255u),float((key>>16u)&255u))*(.688f/255.f)-vec3(.344f);
            jitter.x=.86f*jitter.x+.14f*gust*jitter.z;
            vec3 rel=tile+vec3(.5f)+jitter-o;
            float d=dot(rel,ray);
            vec3 off=rel-ray*d;
            float dist=d*cell;
            float w=cell*(.007f+.009f*(.5f+jitter.z));
            float kernel=w+.006f+min(.18f,spread*max(0.f,dist)*.53f);
            float power=sat(1.f-dot(off,off)*cell*cell/(kernel*kernel));
            if(power>0.f&&d>0.f&&d<maxD){
                float fade=smoothstep(1.08f,3.23f,dist)*(1.f-smoothstep(.45f,1.f,d/17.f));
                glow+=fade*sq(power)*min(1.f,3.6f*w/kernel);
            }
        }
        float nextD=min(edge.x,min(edge.y,edge.z));
        if(nextD>maxD)break;
        if(nextD==edge.x){tile.x+=stepDir.x;edge.x+=stride.x;}
        else if(nextD==edge.y){tile.y+=stepDir.y;edge.y+=stride.y;}
        else{tile.z+=stepDir.z;edge.z+=stride.z;}
    }
    return glow;
}
RT_INLINE float crystals(Air a,vec3 eye,vec3 dir,float limit,float spread,float cell,float speed,uint salt){
    float period=a.clock.xyz.y<0.f?1800.f:a.clock.xyz.z;
    float v=a.clock.xyz.y<0.f?fract(a.clock.xyz.x/period):a.clock.xyz.y;
    float total=speed*period/cell;
    float gust=sin(6.2831853f*v*max(1.f,floor(period*.21f)));
    // A short loop must not force a storm to fall several storeys a second.
    // Cross-fade two time offsets of the very same world-space field instead.
    if(total<7.5f){
        float past=flurry(a,eye,dir,limit,spread,cell,speed,salt,total*(v-1.f),37u,gust);
        float now=flurry(a,eye,dir,limit,spread,cell,speed,salt,total*v,37u,gust);
        return mix(now,past,smoothstep(.16f,.84f,v));
    }
    float laps=max(1.f,floor(total/87.f+.5f));
    float layers=floor(total/laps+.5f);
    return flurry(a,eye,dir,limit,spread,cell,speed,salt,layers*fract(laps*v),uint(layers),gust);
}
// Integrate a column of advecting, overlapping density kernels up from a
// warm flue. The angular footprint is three-dimensional even from above.
// The solid hit cuts the last kernel, including one seen across its rim.
RT_INLINE float condensate(Air a,vec3 eye,vec3 dir,float limit){
    if(a.stack.w<=0.f)return 0.f;
    float strength=min(2.73f,a.medium.xyz.z);
    vec3 side=vec3(1.f,0.f,-.26f);
    vec3 q=eye-a.stack.xyz;
    vec3 mid=q-vec3(0.f,13.f,0.f)-side*(10.f*strength);
    float d=min(limit,max(0.f,-dot(mid,dir)));
    vec3 dist=mid+dir*d;
    if(dot(dist,dist)>sq(24.f+strength*14.f))return 0.f;
    float u=a.clock.xyz.y<0.f?a.clock.xyz.x/1800.f:a.clock.xyz.y;
    float period=a.clock.xyz.y<0.f?1800.f:a.clock.xyz.z;
    float t=6.2831853f*u;
    float rise=t*max(1.f,floor(period*.147f+.51f));
    float bend=t*max(1.f,floor(period*.061f+.3f));
    float extinction=0.f;
    for(int i=0;i<17;++i){
        float v=(float(i)+.22f)/17.f;
        float h=(.27f+.73f*v)*v*29.f;
        float adv=rise-h*.57f;
        float puff=sin(adv)*.24f+.52f+.179f*cos(h*.16f-bend+sin(adv));
        float radius=(.77f+.181f*h)*(.86f+.52f*puff);
        float slide=(.283f+.027f*h)*strength*h;
        vec3 p=q-vec3(slide+sin(h*.46f-bend)*(.131f+.078f*h),h,
                      -.26f*slide+cos(adv)*(.14f+.081f*h));
        float at=-dot(p,dir);
        vec3 off=p+dir*at;
        float radial=dot(off,off)/sq(radius);
        if(radial>2.64f||at>limit+radius||at<-radius)continue;
        float cut=smoothstep(-radius,radius,at)*smoothstep(-radius,radius,limit-at);
        float fleck=field3((off+vec3(h,sin(rise),cos(rise)))*.69f);
        float mask=exp(-1.79f*radial)*(.38f+1.1f*fleck)*cut;
        extinction+=mask*(.068f+.386f*puff)*(1.f-smoothstep(.19f,.99f,v));
    }
    return (1.f-exp(-a.stack.w*extinction))*exp(-a.medium.xyz.x*d/max(100.f,2.1f*a.medium.w));
}
// A short vapour wake along each emitter's local -Z. Only an aircraft
// brushing the cloud floor can seed one. Twin streaks broaden and merge.
RT_INLINE float wakes(Air a,vec3 eye,vec3 dir,float limit){
    float total=0.f;
    for(int i=0;i<3;++i){
        vec3 origin=a.trail[i].xyz;
        float wet=a.trail[i].w;
        if(wet<=.00001f)continue;
        vec3 path=a.travel.xyz;
        vec3 q=eye-origin;
        float tilt=dot(dir,path);
        float d=(tilt*dot(q,path)-dot(q,dir))/max(.0001f,1.f-tilt*tilt);
        // Near-axial views use the distance to the centre of the wake.
        d=mix(d,-dot(q+path*56.f,dir),smoothstep(.972f,1.f,abs(tilt)));
        if(d<0.f||d>limit)continue;
        vec3 pos=q+dir*d;
        float along=-dot(pos,path);
        if(along<4.f||along>181.f)continue;
        vec3 off=pos+path*along;
        if(dot(off,off)>484.f)continue;
        float layers=field3((eye+dir*d-windPath(a)*2.21f)*.078f);
        float r=1.09f+along*.042f;
        float dx=abs(off.x*path.z-off.z*path.x);
        float dy=off.y+along*(.014f+.036f*(layers-.39f));
        float density=exp(-(sq(dx-7.1f)+sq(dy))/(r*r));
        float fade=smoothstep(4.f,21.f,along)*(1.f-smoothstep(21.f,181.f,along));
        total+=wet*fade*density*(.046f+.175f*layers);
    }
    return sat(total);
}
// Front-to-back single scattering. The fog integrator concentrates samples
// towards the observer, while the normalized cloud slab gets its own budget
// even at a grazing angle. The surface depth clips both integrals.
// Sample the light transmittance separately from the much denser view
// integral. One, two or four staggered shadow rays per column are enough
// under overcast light. Query the same acceleration structure as the camera.
#ifdef ASTRA_HOST
template<class Visibility>
RT_INLINE vec3 atmosphere(Air a,vec3 origin,vec3 dir,float depth,vec3 lit,float cone,float sky,
                          float direct,uint& rays,Visibility clearSky){
#else
RT_INLINE vec3 atmosphere(Air a,vec3 origin,vec3 dir,float depth,vec3 lit,float cone,float sky,
                          float direct,inout uint rays){
#endif
    vec3 eye=origin/a.light.w;
    float limit=min(depth/a.light.w,10500.f);
    float vis=a.medium.w;
    float day=a.weather.xyz.x*sky;
    vec3 wind=windPath(a);
    float sun=sat(.5f+.5f*dot(dir,a.light.xyz));
    float inscatter=(.382f+.071f*sun+.102f*sq(sq(sun)))*day;
    float trans=1.f,sum=0.f;
    float fog=a.medium.xyz.x;
    float horizon=max(0.f,1.f-abs(dir.y)*1.65f);
    if(fog>0.f){
        float endAt=min(limit,min(2900.f,vis*3.f));
        if(dir.y>=0.f)endAt=min(endAt,max(0.f,(224.f-eye.y)/max(.000001f,dir.y)));
        float startAt=dir.y<0.f?min(endAt,max(0.f,(eye.y-224.f)/max(.000001f,-dir.y))):0.f;
        int n=max(3,int(a.clock.w*min(1.f,.46f+(endAt-startAt)*.0012f)));
        int taps=a.clock.w>=20.f?4:(a.clock.w>=9.f?2:1);
        int stepCount=(n+taps-1)/taps;
        float shadow=0.f;
        float prev=startAt;
        for(int j=1;j<=n&&trans>.004f&&endAt>startAt;++j){
            float k=float(j)/float(n);
            float warp=mix(k*k,1.f-sq(1.f-k),smoothstep(.031f,.258f,-dir.y));
            float nextT=startAt+(endAt-startAt)*(.28f*k+.72f*warp);
            float t=(prev+nextT)*.5f;
            vec3 pos=eye+dir*t;
            float floorY=relief(pos.x,pos.z,a.terrain.xyz);
            float h=max(0.f,pos.y-floorY);
            vec3 p=(pos-wind*.49f)*vec3(.0138f,.051f,.0097f);
            float bank=field3(p);
            float valley=sat(.51f-.026f*floorY);
            float weight=1.f-smoothstep(5.f,141.f,h);
            float haze=(.135f+.703f*weight)*(.59f+.68f*bank);
            float low=(.57f+1.29f*valley)*smoothstep(.235f,.753f,bank)*(1.f-smoothstep(1.f,24.f,h));
            float groundFog=0.f;
            if(h<6.f){
                float spindrift=field3(p*4.27f-wind*.074f);
                groundFog=a.medium.xyz.z*(.19f+.81f*a.medium.xyz.y)*smoothstep(.43f,.84f,spindrift)*(1.f-smoothstep(.24f,5.8f,h));
            }
            // At grazing angles the height cut needs a soft upper edge.
            float groundWeight=1.f-smoothstep(147.f,224.f,pos.y);
            float rho=(haze+1.83f*low+3.46f*groundFog)*(.14f+.86f*smoothstep(81.f,312.f,t))*groundWeight;
            float segment=1.f-exp(-fog*rho*(nextT-prev)/vis);
            if(direct>0.f&&endAt-startAt>12.f&&(j-1)%stepCount==0){
                float lastK=min(1.f,float(j-1+stepCount)/float(n));
                float lastWarp=mix(lastK*lastK,1.f-sq(1.f-lastK),smoothstep(.031f,.258f,-dir.y));
                float lastT=startAt+(endAt-startAt)*(.28f*lastK+.72f*lastWarp);
                float centre=mix(prev,lastT,.62f);
                vec3 from=eye+dir*centre;
                shadow=0.f;
                if(from.y<147.f&&centre<810.f){
                    ++rays;
#ifdef ASTRA_HOST
                    bool litPoint=clearSky(from*a.light.w,a.light.xyz,279.f*a.light.w);
#else
                    bool litPoint=visible(from*a.light.w,a.light.xyz,279.f*a.light.w);
#endif
                    if(!litPoint)shadow=.293f*direct*(1.f-smoothstep(66.f,147.f,from.y))*
                        (1.f-smoothstep(392.f,810.f,centre))*smoothstep(12.f,54.f,endAt-startAt);
                }
            }
            float source=inscatter*(.889f+.18f*bank+.082f*horizon)*(1.f-shadow);
            sum+=trans*segment*source;
            trans*=1.f-segment;
            prev=nextT;
        }
    }
    // Aerial perspective above the valley. Approach the same neutral
    // horizon on upward and downward rays, even beyond the forest floor.
    float distanceToHaze=max(0.f,limit-485.f);
    float airMass=fog*smoothstep(52.f,227.f,eye.y)*(.19f+.81f*sq(horizon));
    float aerial=1.f-exp(-airMass*distanceToHaze/(1.51f*vis));
    float base=a.weather.xyz.y;
    float k=abs(dir.y)>.00001f?dir.y:.00001f;
    float d1=(base-49.f-eye.y)/k,d2=(base+198.f-eye.y)/k;
    float lo=max(0.f,min(d1,d2)),hi=min(limit,max(d1,d2));
    float fogSum=sum,fogTrans=trans;
    if(dir.y<0.f){sum=0.f;trans=1.f;}
    if(trans>.003f&&lo<hi){
        // For a camera *inside* the cloud, uniform strides put the very
        // first observation 600 m away at grazing angles. Use a projective
        // distance distribution there, keeping the first knots local even
        // when a ray nearly grazes the slab. The last knot still hits hi.
        float closeDeck=1.f-smoothstep(0.f,480.f,abs(eye.y-base));
        float compression=closeDeck*max(0.f,hi-lo-470.f)/592.f;
        int n=max(4,int(a.clock.w*(.86f+.74f*closeDeck)));
        float prev=lo;
        for(int i=0;i<n&&trans>.004f;++i){
            float u=float(i+1)/float(n);
            float nextT=lo+(hi-lo)*u/(1.f+compression*(1.f-u));
            float distanceToSample=.5f*(prev+nextT);
            float stride=nextT-prev;
            prev=nextT;
            vec3 pos=eye+dir*distanceToSample;
            float density=scud(a,pos);
            float segment=1.f-exp(-.0097f*stride*density);
            float shade=.096f+.124f*sun+.189f*field2((pos.x-wind.x*2.f)*.004f,(pos.z-wind.z*2.f)*.004f)-.129f*density;
            // A cloud many kilometres beyond the observer shares the
            // horizon's airlight. Apply this even if its own depth is opaque.
            float reach=max(0.f,distanceToSample-411.f);
            float veil=1.f-exp(-reach*fog*(.24f+.76f*sq(horizon))/(vis*1.13f));
            sum+=trans*segment*mix(day*shade,inscatter,veil);
            trans*=1.f-segment;
        }
    }
    // Process the cloud slab first when looking down from the aircraft.
    if(dir.y<0.f){sum+=trans*fogSum;trans*=fogTrans;}
    if(depth>=1.e6f)lit=vec3(ceilingLight(a,eye,dir)*day);
    vec3 radiance=mix(lit,vec3(inscatter),aerial*(1.f-smoothstep(.01f,.22f,dir.y)))*trans+vec3(sum);
    if(a.stack.w>0.f)radiance=mix(radiance,vec3(day*.774f),condensate(a,eye,dir,limit));
    if(a.travel.w>0.f)radiance=mix(radiance,vec3(day*.49f),wakes(a,eye,dir,limit)*trans);
    if(a.medium.xyz.y>.001f&&eye.y<base+150.f){
        float snow=crystals(a,eye,dir,limit,cone,1.57f,.97f,1u);
        snow+=.68f*crystals(a,eye,dir,limit,cone,3.47f,1.52f,2u);
        radiance+=vec3(snow*day*min(2.f,.41f+.86f*a.medium.xyz.y));
    }
    return radiance;
}
#undef RT_INLINE
