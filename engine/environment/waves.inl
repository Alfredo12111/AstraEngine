// Shared C++ and GLSL. Position, attenuation lengths, wave numbers and
// displacements are all in metres, independent of the generator scale.
OPT_INLINE float datum(OPT_READ(WaterFrame) w,vec3 q){
    bool upper=q.x>=w.bounds.xyz.x&&q.x<=w.bounds.xyz.y&&q.z>=w.bounds.xyz.z&&q.z<=w.bounds.w;
    return upper?w.levels.xyz.x:w.levels.xyz.y;
}
OPT_INLINE vec3 beer(vec3 coefficient,float distanceM){
    return vec3(exp(-distanceM*coefficient.x),exp(-distanceM*coefficient.y),exp(-distanceM*coefficient.z));
}
OPT_INLINE float power4(float x){return sq(sq(x));}
OPT_INLINE float power8(float x){return sq(power4(x));}
OPT_INLINE vec3 nearestSpill(OPT_READ(WaterFrame) w,vec3 q){
    float best=1.e7f;vec3 centre=vec3(0.f);
    for(int j=0;j<10;++j){
        float radius=w.impacts[j].w;
        if(radius<=0.f)continue;
        vec3 delta=q-w.impacts[j].xyz;
        float relative=dot(delta,delta)/sq(radius);
        if(relative<best){
            best=relative;
            centre=vec3(delta.x,radius,delta.z);
        }
    }
    if(best>64.f)return vec3(0.f);
    return centre;
}
OPT_INLINE vec3 waveComponent(vec3 q,float kx,float kz,float amplitude,float phase){
    float angle=kx*q.x+kz*q.z-phase;
    float u=amplitude*cos(angle);
    return vec3(kx*u,amplitude*sin(angle),kz*u);
}
// Drop impacts emit finite radial packets. Their launch phase also
// determines the position of the suspended drops in the medium. Evaluate
// the last three fronts so an oscillator wrap never resets a visible ring.
OPT_INLINE vec3 capillaryRings(OPT_READ(WaterFrame) w,vec3 q,float footprint){
    vec3 d=vec3(0.f);
    if(footprint>.39f||w.budget.w<=0.f)return d;
    for(int i=0;i<4;++i){
        float period=w.springs[i].w;
        if(period<=0.f)continue;
        vec3 v=q-w.springs[i].xyz;
        if(sq(v.x)+sq(v.z)>124.f||abs(q.y-w.packets[i].xyz.x)>2.f)continue;
        float r=max(.03f,sqrt(sq(v.x)+sq(v.z)));
        for(int j=0;j<3;++j){
            float age=w.packets[i].xyz.z+float(j)*period;
            float life=min(4.8f,3.f*period);
            if(age>life)continue;
            float t=(r-1.57f*age);
            float a=.0176f*exp(-.468f*age-4.61f*t*t);
            a*=smoothstep(0.f,.083f,age)*(1.f-smoothstep(.64f*life,life,age));
            float theta=14.f*t;
            float s=sin(theta);
            float f=a*(14.f*cos(theta)-9.22f*t*s)/r;
            d+=vec3(v.x*f,a*s,v.z*f);
        }
    }
    return d*((1.f-smoothstep(.103f,.39f,footprint))*w.budget.w);
}
// The middle channel is height. X and Z are analytic derivatives of the
// same surface. Unresolved capillaries are band limited at the probe.
OPT_INLINE vec3 waves(OPT_READ(WaterFrame) w,vec3 q,vec3 contact,float footprint){
    vec3 s=w.swell.xyz,v=w.capillary.xyz;
    float drift=.41f+.76f*field2(.0057f*q.x,.0079f*q.z);
    vec3 d=waveComponent(q,.044f,.081f,.176f,s.x)
          +waveComponent(q,.149f,-.037f,.091f,s.y)
          +waveComponent(q,-.152f,.254f,.051f,s.z)
          +waveComponent(q,.026f,-.031f,.203f,w.swell.w);
    float fine=1.f-smoothstep(.51f,6.f,footprint);
    d+=1.47f*fine*(waveComponent(q,.527f,.411f,.024f,v.x)
        +waveComponent(q,-.386f,.937f,.016f,v.y)
        +waveComponent(q,1.721f,-.313f,.009f,v.z)
        +waveComponent(q,-1.82f,-1.628f,.0058f,w.capillary.w));
    if(contact.y>0.f){
        float r=max(.04f,sqrt(sq(contact.x)+sq(contact.z)));
        float envelope=exp(-r/(1.79f*contact.y))*w.budget.w;
        float angle=r*.37f-v.y;
        float slope=envelope*(.177f*cos(angle)+.093f*cos(.85f*r-w.capillary.w))/r;
        d+=vec3(slope*contact.x,envelope*(.48f*sin(angle)+.109f*sin(.85f*r-w.capillary.w)),slope*contact.z);
    }
    return (d*drift+capillaryRings(w,q,footprint))*w.optics.xyz.z;
}
OPT_INLINE float impactFoam(OPT_READ(WaterFrame) w,vec3 q,vec3 contact){
    if(contact.y<=0.f)return 0.f;
    float r=sqrt(sq(contact.x)+sq(contact.z))/contact.y;
    float churn=field2(q.x*.16f+.53f*cos(w.stream.xyz.x),q.z*.15f+.54f*sin(w.stream.xyz.y));
    float wake=sin(r*22.f-w.capillary.xyz.y+3.f*churn);
    return sat(w.budget.w*(1.f-smoothstep(.06f,1.71f,r+.54f*churn-.13f*wake))*(.32f+1.07f*churn));
}
// Surface Hessian packed as xx, xz, zz. The determinant of the displaced
// ray map measures concentration at a receiver. Finite angular extent
// limits the singularity at a fold. No looping caustic texture is sampled.
OPT_INLINE vec3 curvature(vec3 q,float x,float z,float a,float phase){
    return vec3(x*x,x*z,z*z)*(-a*sin(x*q.x+z*q.z-phase));
}
OPT_INLINE float focusMetric(vec3 h,float reach){
    float det=(1.f+reach*h.x)*(1.f+reach*h.z)-sq(reach*h.y);
    return 1.f/(.149f+abs(det));
}
OPT_INLINE float caustic(OPT_READ(WaterFrame) w,vec3 q,vec3 light,float level,float footprint){
    float height=q.y-level;
    if(abs(height)>246.f||w.optics.w<=0.f||w.optics.xyz.z<=0.f)return 0.f;
    vec3 p=q+light*(abs(height)/max(.33f,light.y));
    p.y=level;
    vec3 s=w.swell.xyz,v=w.capillary.xyz;
    float depth=abs(height);
    // Advect the shorter crests by the oblique swell. A stationary
    // sinusoidal lattice would project an implausibly regular crosshatch.
    float a=sin(.041f*p.x-.087f*p.z-s.y);
    float c=sin(.124f*p.x+.021f*p.z-s.x);
    float b=sin(.072f*p.z+.03f*p.x-w.swell.w);
    p+=vec3(4.31f*a+2.41f*b,0.f,2.38f*c+2.09f*a);
    vec3 h=curvature(p,.044f,.081f,.176f,s.x)+curvature(p,.149f,-.037f,.091f,s.y)
        +curvature(p,-.152f,.254f,.051f,s.z)+curvature(p,.026f,-.031f,.203f,w.swell.w);
    p+=vec3(.72f*c+.63f*sin(.46f*p.z-v.z),0.f,.83f*b+.31f*sin(.51f*p.x-v.y));
    vec3 small=curvature(p,.527f,.411f,.024f,v.x)+curvature(p,-.386f,.937f,.016f,v.y);
    float k=.41f+.76f*field2(.0057f*p.x,.0079f*p.z);
    float reach=k*w.optics.xyz.z*(height>0.f?-1.f:1.f);
    float broad=focusMetric(h,reach*(178.f+2.99f*depth));
    float fine=focusMetric(h+small,reach*(44.f+.58f*depth));
    float pattern=.69f*max(0.f,broad-.82f)+max(0.f,fine-.84f)*(1.f-smoothstep(.54f,5.f,footprint));
    return pattern*exp(-depth*.016f)*w.optics.w*min(1.f,w.optics.xyz.z*1.7f);
}
