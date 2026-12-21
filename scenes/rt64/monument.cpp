#include "site.hpp"
#include "engine/geometry/surface.hpp"
namespace astra::north {
namespace {
using geometry::spline;
using geometry::sheet;
using geometry::Section;
using geometry::loft;
using Rows=std::initializer_list<Section>;
float bell(float t,float w){return std::exp(-sq(t/w));}
float fold(float u){return std::sin(u)-.34f*std::sin(2*u)+.11f*std::sin(3*u);}
float around(float theta,float target,float w){return std::exp(-(1-std::cos(theta-target))*2/(w*w));}
// Widen the centre of a fold while pinching its returns into the stone.
void hem(Builder& b,U mat,std::initializer_list<V> arc,float width,float depth,V normal=z,int sides=10){
    std::span<const V> p(arc.begin(),arc.size());
    sheet(b,sides,int(arc.size())*4,true,mat,[&](float u,float v){
        V t=unit(spline(p,v+.001f)-spline(p,v-.001f)),side=unit(cross(normal,t),tangent(t));
        V n=unit(cross(t,side));
        float taper=.018f+.982f*std::pow(std::max(0.f,std::sin(v*pi)),.52f);
        return spline(p,v)+(side*(width*std::cos(tau*u))+n*(depth*std::sin(tau*u)))*taper;
    });
}
void rounded(Builder& b,V p,V radii,U mat,M pose={},int n=16){
    // Exact fan poles and analytic ellipsoid normals survive the subsequent
    // face and sword coordinate transforms at the monument's full scale.
    Builder form("Ellipsoid");
    form.ball({},1,mat,n,n/2);
    b.append(form.take(),move(p)*pose*scale(radii)*rx(-pi*.5f));
}
void standing(Builder& b,const Finishes& f){
    const U mat=f.statue;
    // The forward knee emerges from the fabric. Its shin and heel rejoin a
    // common hem on the lee side, where the load-bearing dress flares back.
    loft(b,x,{{{-2.62f,.15f,4.24f},1.14f,1.28f},{{-2.65f,1.11f,4.04f},1.06f,1.34f},
        {{-2.77f,3.41f,3.77f},.94f,1.05f},{{-3.01f,7.43f,3.85f},1.52f,1.71f},
        {{-3.16f,11.07f,4.37f},1.81f,2.09f},{{-3.26f,14.52f,5.31f},1.74f,1.95f},
        {{-3.17f,16.04f,5.02f},2.12f,2.36f},{{-2.85f,21.37f,3.07f},2.82f,3.12f},
        {{-2.26f,26.95f,.42f},3.11f,3.27f},{{-2.12f,29.72f,.14f},2.51f,2.78f}},mat,30,47);
    for(float side:{-1.f,1.f}){
        V heel=side<0?V{-2.7f,0,3.71f}:V{4.67f,0,-5.81f};
        M tr=ry(side<0?-.19f:.82f);
        rounded(b,heel+tr.vec({0,.539f,1.14f}),{1.19f,.737f,2.97f},mat,tr,24);
        rounded(b,heel+tr.vec({0,1.07f,.63f}),{1.08f,.921f,2.04f},mat,tr);
        for(int i=0;i<5;++i){
            float size=.382f-.033f*i;
            V base=heel+tr.vec({side*(.482f*i-.8f),.38f,3.79f-.165f*i});
            rounded(b,base,{size,size,1.96f*size},mat,tr,12);
        }
    }
    const Section skirt[]={
        {{1.5f,.04f,-2.96f},8.14f,9.72f},{{1.44f,2.9f,-2.92f},7.73f,8.78f},
        {{1.27f,6.48f,-2.24f},7.32f,7.59f},{{1.41f,10.43f,-1.76f},6.19f,6.54f},
        {{1.3f,14.76f,-.69f},5.97f,5.88f},{{.83f,18.31f,-.42f},5.69f,5.67f},
        {{.57f,22.19f,-.16f},5.76f,5.43f},{{.15f,25.84f,.08f},5.87f,4.87f},
        {{.18f,29.47f,-.04f},5.29f,4.18f},{{-.31f,32.93f,-.03f},4.24f,3.06f}};
    sheet(b,136,91,true,mat,[&](float u,float v){
        Section s=spline<Section>(skirt,v);
        float a=u*tau,sa=std::sin(a),ca=std::cos(a);
        float front=around(a,-.65f+.14f*v,.59f);
        float gather=(.21f+.61f*(1-v))*(1-.81f*front);
        float furrow=fold(12*a-1.21f*v+1.67f*std::sin(a+v*4.61f)+.67f*std::sin(v*8.17f+2*a));
        float crease=fold(21*a+2.53f*v+3.73f*std::sin(2*a-v*4.73f));
        float fall=gather*(furrow+.37f*crease+.16f*fold(a*32+v*6.9f));
        float stride=front*bell(v-.428f,.206f);
        float hemline=(1-smooth(0,.126f,v))*(.3f+3.17f*front+2.64f*around(a,4.37f,.71f)+.45f*furrow);
        float trail=around(a,2.64f,.72f)*bell(v-.27f,.34f);
        V p=s.p+V{sa*(s.a+fall),hemline,ca*(s.b+fall)};
        p.x+=5.01f*trail-.86f*stride;p.z+=1.73f*stride-5.17f*trail;
        p.z-=1.03f*around(a,-.06f+.24f*v,.13f)*bell(v-.52f,.39f);
        return p;
    });
    // Folded trails, the diagonal tension lines over the bent leg and the
    // narrow undercut just below the sash.
    hem(b,mat,{{-.02f,29,4.57f},{-1.23f,24,5.12f},{-.7f,19.31f,5.9f},{.3f,13.6f,5.2f},
        {1.28f,7.76f,5.34f},{1.1f,1.6f,6.8f}},.57f,.57f);
    hem(b,mat,{{-5.42f,24.f,2.96f},{-4.22f,21.4f,5.31f},{-2.48f,19.05f,6.72f},
        {-1.18f,17.02f,6.21f}},.274f,.221f);
    hem(b,mat,{{-5.39f,17.33f,5.02f},{-4.23f,15.56f,6.62f},{-3.1f,14.24f,7.03f},
        {-1.22f,13.47f,5.9f}},.239f,.239f);
    hem(b,mat,{{3.24f,28.03f,3.76f},{4.87f,22.82f,4.02f},{4.53f,16.43f,4.98f},
        {5.59f,12.43f,4.14f},{5.27f,6.9f,4.61f},{6.14f,.4f,5.11f}},.6f,.63f);
    // Angled pelvic girdle and thorax. The cut of the drapery follows the
    // shoulders rather than a symmetrical vertical sweep.
    const Section torso[]={
        {{.04f,25.64f,.17f},5.76f,4.07f},{{0,28.28f,.1f},5.19f,3.97f},
        {{-.22f,31.31f,.12f},4.31f,3.24f},{{-.43f,33.77f,.08f},4.32f,3.13f},
        {{-.59f,36.63f,.13f},4.86f,3.39f},{{-.74f,38.61f,.2f},5.18f,3.33f},
        {{-.47f,40.45f,.06f},5.85f,3.09f},{{-.22f,41.49f,.01f},5.62f,2.64f},
        {{-.1f,42.82f,.17f},3.25f,2.07f},{{0,43.14f,.11f},1.56f,1.67f}};
    sheet(b,108,63,true,mat,[&](float u,float v){
        Section s=spline<Section>(torso,v);
        float a=u*tau;
        float c=std::cos(a),w=std::sin(a);
        float stretch=.286f*fold(a*10+2.31f*std::sin(a-4*v)+8.11f*v)+.088f*fold(28*a+7*v);
        float chest=bell(v-.55f,.138f)*(around(a,-.439f,.417f)+around(a,.451f,.422f));
        stretch*=.42f+.68f*std::abs(w);
        V p=s.p+V{(s.a+stretch)*w,-w*(v-.45f)*2.38f,(s.b+stretch)*c+1.02f*chest};
        return ry((v-.5f)*.48f).point(p);
    });
    for(int i=0;i<4;++i){
        float d=i*.806f;
        hem(b,mat,{{-5.72f,24.31f+d,1.1f},{-5.17f,27.19f+d,3.1f},{-2.98f,29.03f+d,4.19f},
            {.46f,30.42f+d,3.82f},{3.68f,32.29f+d,2.8f},{4.56f,34.91f+d,1.39f}},
            i==0?.707f:.483f,.434f+.06f*i);
    }
    hem(b,mat,{{-5.13f,29.09f,2},{-5.4f,33.68f,2.34f},{-4.37f,38.19f,3.61f},
        {-4.87f,42.34f,1.83f},{-5.11f,43.33f,.07f},{-4.86f,42.47f,-2.24f}},.78f,.65f);
    hem(b,mat,{{-2.96f,33.09f,3.14f},{-1.63f,36.48f,4.26f},{-.63f,39.12f,3.93f},
        {1.83f,41.33f,2.89f},{3.45f,42.26f,1.4f},{3.62f,42.29f,-1.23f}},.492f,.4f);
    hem(b,mat,{{-4.7f,33.16f,1.95f},{-3.2f,36.2f,3.22f},{-1.53f,40.49f,3.72f},
        {.96f,41.55f,2.64f},{3.16f,42.53f,.53f}},.277f,.301f);
    // The free end of the mantle curls out into the wind behind the left arm.
    const Section mantle[]={{{-4,41.84f,-.79f},1.2f,1.46f},{{-2,39.81f,-3.17f},2.69f,1.19f},
        {{2.8f,38.65f,-5.17f},2.61f,1.5f},{{5.72f,38.01f,-9.3f},2.77f,1.54f},
        {{7.99f,35.63f,-12.46f},3.44f,1.89f},{{9.96f,34.18f,-15.79f},3.76f,1.58f},
        {{12.57f,35.16f,-18.92f},2.29f,.83f},{{12.92f,36.53f,-19.58f},.145f,.16f}};
    geometry::sections(b,y,mantle,mat,58,59,[](float a,float v,V p){
        float wave=fold(6*a+4.27f*v+std::sin(9.2f*v))*.168f+.144f*fold(4*a-6.82f*v);
        return V{p.x*(1+wave),p.y*(1+wave*1.77f),.44f*std::sin(3*a+v*7.3f)};
    });
}
// Broad chisel planes and asymmetric raised ridges. Keep each lock joined to
// the crown before parting the ends. Its frame follows the centreline.
void lock(Builder& b,U mat,Rows rows,V guide,float twist){
    geometry::sections(b,guide,{rows.begin(),rows.size()},mat,28,35,[=](float a,float v,V p){
        float t=a+v*twist;
        float flutes=.88f*fold(5*t+.74f*std::sin(v*5.81f))+.32f*fold(9*t-3.3f*v);
        float k=.89f+.171f*flutes+.117f*std::sin(3*a+v*4.82f);
        return V{p.x*k,p.y*k,.149f*std::sin(3*a-v*6.f)*std::sin(pi*v)};
    });
}
void windswept(Builder& b,U m){
    // Rear wave at the nape. Upper edge breaks into two lifted masses.
    lock(b,m,{{{-.11f,4.39f,-.56f},1.47f,1.68f},{{-.13f,4.27f,-1.73f},2.03f,2.47f},
        {{.27f,3.72f,-3.24f},1.74f,2.43f},{{.94f,3.54f,-4.22f},1.44f,1.98f},
        {{1.98f,3.71f,-5.1f},1.1f,1.44f},{{2.49f,4.01f,-5.4f},.174f,.155f}},y,-1.08f);
    lock(b,m,{{{-.46f,2.32f,-1.27f},.51f,1.29f},{{.16f,2.18f,-2.06f},1.09f,2.16f},
        {{.59f,1.91f,-3.33f},.836f,2.09f},{{1.5f,1.78f,-4.69f},.752f,1.99f},
        {{2.27f,2.f,-5.53f},.642f,1.33f},{{2.72f,1.69f,-6.16f},.183f,.223f}},y,.26f);
    // A wide brow curl falling diagonally onto the part, with a lifted tip.
    lock(b,m,{{{-.82f,4.59f,1.13f},.48f,.48f},{{-.54f,5.08f,1.63f},.85f,.76f},
        {{-.13f,5.47f,2.07f},.62f,.72f},{{.79f,5.94f,1.91f},.49f,.91f},
        {{1.84f,5.72f,1.59f},.449f,.835f},{{2.56f,5.79f,1.22f},.37f,.684f},
        {{2.98f,6.3f,.98f},.292f,.42f},{{3.05f,6.63f,.93f},.075f,.119f}},z,-.77f);
    lock(b,m,{{{-.91f,5.47f,.13f},1.15f,.97f},{{-.27f,5.58f,.61f},1.246f,1.12f},
        {{.74f,5.89f,.33f},1.098f,1.44f},{{1.74f,5.82f,-.29f},.93f,1.48f},
        {{2.4f,5.74f,-1.71f},.84f,1.31f},{{3.18f,5.92f,-2.66f},.632f,.868f},
        {{3.56f,6.39f,-3.f},.088f,.128f}},y,-.67f);
    for(float k:{0.f,1.f,2.f}){
        float h=4.99f-k*.727f;
        lock(b,m,{{{1.267f,h+.485f,-.108f},.612f,.599f},{{1.968f,h+.055f,.243f},.743f,.736f},
            {{2.51f+.164f*k,h-.257f,-.051f},.711f,.952f},{{2.88f+.157f*k,h-.854f,-.728f},.87f,1.19f},
            {{3.76f+.236f*k,h-.427f,-1.31f},.838f,1.079f},{{4.86f-.09f*k,h-.247f+.14f*k,-1.77f-.26f*k},.703f,.857f},
            {{5.05f-.017f*k,h+.21f,-2.29f-.48f*k},.374f,.43f},{{5.24f-.216f*k,h+.61f-.43f*k,-2.69f-.741f*k},.079f,.092f}},y,.55f-.54f*k);
    }
    lock(b,m,{{{1.26f,4.91f,.561f},.34f,.52f},{{1.96f,4.426f,.841f},.501f,.561f},
        {{2.39f,3.497f,.739f},.548f,.627f},{{2.99f,3.193f,.19f},.452f,.719f},
        {{3.53f,3.326f,-.04f},.303f,.373f},{{3.961f,3.549f,.051f},.044f,.041f}},z,-.46f);
    lock(b,m,{{{1.13f,4.36f,-.68f},1.047f,.742f},{{2.63f,3.44f,-1.48f},1.558f,1.492f},
        {{3.42f,3.27f,-2.55f},1.631f,1.35f},{{4.084f,3.88f,-3.536f},.801f,1.237f},
        {{4.651f,4.11f,-3.98f},.184f,.251f}},y,.69f);
    // The underside of the high wave breaks into two pointed folds.
    lock(b,m,{{{.634f,5.52f,1.76f},.289f,.405f},{{1.28f,5.476f,1.807f},.294f,.415f},
        {{1.943f,5.202f,1.667f},.347f,.517f},{{2.369f,4.937f,1.481f},.218f,.386f},
        {{2.855f,4.913f,1.167f},.058f,.065f}},y,.34f);
    lock(b,m,{{{1.35f,4.35f,.791f},.236f,.378f},{{1.732f,4.18f,.843f},.203f,.421f},
        {{2.052f,3.78f,.941f},.266f,.414f},{{2.337f,3.36f,.899f},.146f,.377f},
        {{2.833f,3.573f,.761f},.159f,.239f},{{3.413f,3.964f,.126f},.036f,.052f}},z,-.28f);
    // Tighter combed waves on the windward temple. Face the low silhouette
    // away from the raised guard, leaving daylight between it and the grip.
    for(float k:{0.f,1.f,2.f,3.f}){
        float h=5.83f-k*.727f;
        lock(b,m,{{{-.32f-.32f*k,h-.29f,1.308f-.145f*k},.397f,.512f},
            {{-.94f-.265f*k,h+.04f,.934f-.051f*k},.487f,.772f},
            {{-1.61f-.165f*k,h-.255f,.128f-.223f*k},.737f,.732f},
            {{-2.08f-.126f*k,h-.4f,-.986f-.119f*k},.542f,.656f},
            {{-2.36f+.02f*k,h-.556f,-2.17f-.057f*k},.67f,.66f},
            {{-2.02f+.29f*k,h-.97f,-3.46f},.625f,.719f},
            {{-1.24f+.406f*k,h-.95f,-4.55f},.48f,.57f},
            {{-.72f+.39f*k,h-.75f,-5.114f-.21f*k},.026f,.04f}},y,-.5f+.242f*k);
    }
}
void call(Builder& b,const Finishes& f){
    U mat=f.statue;
    loft(b,x,{{{-.32f,40.72f,.12f},2.62f,2.34f},{{-.28f,42.68f,.18f},1.74f,1.95f},
        {{-.17f,44.26f,.32f},1.49f,1.62f},{{-.18f,45.52f,.175f},1.57f,1.43f},
        {{-.253f,46.44f,.02f},1.429f,1.196f},{{-.314f,47.39f,-.32f},1.371f,1.109f}},mat,36,24);
    hem(b,mat,{{-2.21f,42.23f,1.25f},{-1.38f,43.37f,1.48f},{-.95f,45.04f,1.61f},{-.69f,46.43f,1.61f}},.284f,.226f);
    M turn=move({.17f,45.36f,.41f})*ry(.948f)*rx(.044f)*rz(-.016f);
    Builder face("The call");
    // One continuous surface for sockets, brow, cheeks, nose, the carved
    // opening of the mouth and jaw. The angular sampling is concentrated
    // on the forward-facing half, including the rims of the eyes and lips.
    const Section skull[]={
        {{0,-.384f,1.251f},.14f,.234f},{{0,-.218f,1.048f},.627f,1.117f},
        {{0,.243f,.64f},1.076f,1.542f},{{0,.723f,.263f},1.457f,1.891f},
        {{0,1.17f,.186f},1.664f,1.971f},{{0,1.733f,.097f},1.811f,2.064f},
        {{0,2.261f,.043f},1.917f,2.145f},{{0,2.765f,-.026f},1.925f,2.149f},
        {{0,3.189f,-.137f},1.898f,2.189f},{{0,3.737f,-.164f},1.967f,2.299f},
        {{0,4.48f,-.191f},1.911f,2.242f},{{0,5.073f,-.193f},1.79f,1.948f},
        {{0,5.788f,-.204f},1.367f,1.449f},{{0,6.185f,-.194f},.55f,.847f},
        {{0,6.267f,-.17f},.062f,.075f}};
    struct Sample {V p;U finish;};
    auto chisel=[&](float u,float v){
        auto sec=spline<Section>(skull,v);
        float angle=tau*u-.654f*std::sin(tau*u);
        float h=sec.p.y,xx=std::sin(angle)*sec.a,aw=std::abs(xx);
        float plane=sec.b*std::cos(angle);
        U id=mat;
        if(plane>0){
            float cheek=.211f*bell(aw-1.206f,.567f)*bell(h-2.351f,.573f);
            float chin=.113f*bell(aw,.535f)*bell(h-.018f,.301f);
            float crease=-.087f*bell(aw-.86f+.214f*sq(h-.77f),.092f)*bell(h-1.365f,.675f);
            float hollow=-.145f*bell(aw-1.47f,.341f)*bell(h-1.64f,.632f);
            float jaw=.134f*bell(aw-.708f,.301f)*bell(h-.217f,.541f);
            // The lip is cut in two planes. The sides draw down into a
            // narrow U with a flattened facet at its base. The back is
            // undercut at the top, with a ledge catching light from below.
            float lipH=h-.944f+.041f*bell(aw,.131f);
            float halfWidth=.558f+.01f*bell(h-.987f,.18f)-.127f*(1-smooth(.24f,.973f,h));
            float m=std::pow(std::pow(aw/halfWidth,2.884f)+std::pow(std::abs(lipH)/.424f,3.036f),.34f);
            float cry=-(.473f+.306f*smooth(.46f,1.17f,h))*(1-smooth(.495f,1.024f,m));
            float rim=.089f*bell(m-1.116f,.254f)+.061f*bell(m-1.422f,.268f);
            rim+=.136f*sat(1.207f-4.97f*std::abs(h-.302f-.479f*aw*aw))*(1-smooth(.32f,.624f,aw));
            rim-=.067f*bell(aw-.61f+.178f*sq(h-.931f),.052f)*bell(h-.682f,.52f);
            rim-=.062f*bell(h-.064f,.131f)*bell(aw,.481f);
            rim+=.063f*bell(aw-.136f,.081f)*bell(h-1.517f,.181f);
            rim-=.052f*bell(h-1.631f+.798f*aw*aw,.064f)*bell(aw,.4f);
            rim-=.036f*bell(aw,.043f)*bell(h-.302f,.114f);
            if(m<.772f&&h>.681f+.207f*aw*aw)id=f.granite;
            // The bridge tapers into a pair of wing planes and inset nares.
            float root=.368f*sat(1.267f-aw*3.113f)*bell(h-2.852f,.873f);
            float nose=(.517f*bell(aw,.349f)+.378f*bell(aw-.391f,.164f))*bell(h-2.112f,.323f);
            float noseTip=.148f*bell(aw,.16f)*bell(h-1.902f,.174f);
            float nares=bell(aw-.336f,.145f)*bell(h-1.876f-.19f*aw,.086f);
            if(nares>.551f)id=f.cast;
            // Stone eyelids and irises. Deep, chamfered upper lids, a taut
            // lower edge and an incision which looks to the outstretched hand.
            float ex=(aw-.971f)/.492f;
            float ey=h-3.014f+.044f*ex;
            float socket=-.36f*bell(ex,1.28f)*bell(ey,.439f);
            float orb=.281f*bell(ex,.981f)*bell(ey,.257f);
            float opening=std::max(0.f,1-ex*ex);
            float eyelid=std::pow(opening,.57f);
            float upper=.236f*eyelid,lower=-.139f*std::pow(opening,.332f);
            float lids=(.083f*bell(ey-upper,.067f)+.063f*bell(ey-lower,.044f))*(1-smooth(.82f,1.18f,std::abs(ex)));
            lids+=.13f*bell(ey-.318f+.156f*ex*ex,.077f)*(1-smooth(.936f,1.573f,std::abs(ex)));
            float ring=.107f*bell(ey-.461f+.178f*ex*ex,.081f)*bell(ex,1.19f);
            ring-=.053f*bell(ey+.301f+.089f*ex,.09f)*bell(ex,1.17f);
            float pupil=bell(xx-(xx>0?1.203f:-.717f),.212f)*bell(ey-.006f,.206f);
            float basin=ey>lower&&ey<upper?pupil:0.f;
            if(basin>.459f)id=f.cast;
            // Straight chisel cuts under the brow turn to broken facets at
            // the temples. The inside creases carry up into the forehead.
            float arch=3.671f+.357f*sat((aw-.354f)/.747f)-.377f*sat((aw-1.101f)/.718f);
            float db=h-arch;
            float brow=.263f*sat(1.391f-std::abs(db)*(db>0?3.91f:5.31f))*
                smooth(.095f,.316f,aw)*(1-smooth(1.46f,1.828f,aw));
            float furrow=-.052f*bell(aw-.189f-.249f*(h-3.762f),.079f)*bell(h-3.892f,.207f);
            plane+=smooth(0,.65f,plane)*(cheek+chin+crease+hollow+jaw+cry+rim+root+nose+noseTip-.23f*nares+
                socket+orb+lids+ring-.159f*basin+brow+furrow);
        }
        return Sample{sec.p+V{xx,0,plane},id};
    };
    face.append(geometry::patch("Carved expression",234,202,true,
        [&](float u,float v){return chisel(u,v).p;},[&](float u,float v){return chisel(u,v).finish;}));
    for(float side:{-1.f,1.f}){
        rounded(face,{side*1.954f,2.493f,-.11f},{.25f,.591f,.341f},mat,rx(.34f));
        hem(face,mat,{{side*2.033f,2.066f,-.11f},{side*2.173f,2.147f,-.286f},
            {side*2.184f,2.764f,-.441f},{side*2.098f,3.001f,-.153f},
            {side*2.138f,2.766f,.123f},{side*2.153f,2.387f,.051f}},.063f,.071f,x);
    }
    windswept(face,mat);
    b.append(face.take(),turn);
}
void gesture(Builder& b,const Finishes& f){
    U mat=f.statue;
    // The right arm bends into a closed hand. The left forearm rolls to
    // expose the palm and a displaced thumb above the splayed fingers.
    loft(b,z,{{{-3.56f,40.57f,.47f},2.41f,2.14f},{{-5.82f,41.97f,.91f},2.057f,2.03f},
        {{-7.66f,43.51f,1.62f},1.604f,1.753f},{{-9.72f,45.67f,2.87f},1.34f,1.49f},
        {{-10.56f,46.6f,3.45f},1.187f,1.296f},{{-11.58f,47.73f,4.16f},1.332f,1.371f},
        {{-12.93f,49.94f,5.25f},1.01f,1.061f},{{-14.05f,51.98f,6.14f},.829f,.871f},
        {{-14.54f,52.64f,6.25f},1.06f,.991f}},mat,28,38);
    loft(b,z,{{{3.81f,40.56f,-.61f},2.32f,2.04f},{{5.79f,40.27f,-1.26f},2.17f,2.12f},
        {{7.89f,40.05f,-1.89f},1.519f,1.718f},{{9.94f,39.981f,-2.417f},1.386f,1.426f},
        {{11.84f,40.157f,-2.96f},1.187f,1.216f},{{13.88f,40.71f,-3.23f},1.35f,1.29f},
        {{16.13f,41.19f,-3.72f},1.018f,.996f},{{18.47f,41.9f,-4.113f},.894f,.655f},
        {{19.88f,42.06f,-4.38f},1.27f,.621f},{{20.66f,42.01f,-4.467f},1.173f,.506f}},mat,27,46);
    for(int i=0;i<4;++i){
        float shift=.605f*i-.838f;
        float e=23.97f-.34f*i-std::abs(i-1)*.21f;
        float lift=.45f-.183f*i;
        loft(b,y,{{{20.2f,42.017f,-4.35f+shift},.389f,.364f},{{21.079f,41.898f,-4.42f+1.08f*shift},.276f,.257f},
            {{e-.87f,41.909f+lift*.45f,-4.574f+shift*1.36f},.203f,.21f},
            {{e-.21f,42.147f+lift,-4.74f+shift*1.64f},.176f,.197f},
            {{e,42.251f+lift,-4.771f+shift*1.64f},.012f,.018f}},mat,12,15);
    }
    loft(b,z,{{{18.93f,42.084f,-3.871f},.649f,.643f},{{19.47f,42.66f,-3.351f},.513f,.486f},
        {{20.01f,43.39f,-3.182f},.399f,.36f},{{21.18f,43.728f,-3.271f},.236f,.206f},
        {{21.45f,43.92f,-3.349f},.041f,.031f}},mat,16,21);
    for(float side:{-1.f,1.f}){
        V shoulder{4.96f*side,side<0?41.62f:40.47f,-side*1.14f};
        V direction=unit(V{side,side<0?.691f:-.097f,-.26f*side});
        // Gather a continuous sheet over the deltoid. The folds wander as
        // they tighten across the top and sag below the extended arm.
        sheet(b,74,58,true,mat,[&](float u,float v){
            float a=tau*u;
            float rise=std::cos(a),forward=std::sin(a);
            V up=unit(y-direction*dot(direction,y)),out=unit(cross(direction,up));
            float k=std::sin(pi*v);
            float stress=2.12f*std::cos(a+.63f)+.47f*std::sin(3*a-1.12f);
            float phase=v*15.68f+stress;
            float cloth=.196f*fold(phase)+.091f*fold(phase*1.72f+a)+.072f*std::cos(5*a+v);
            float r=1.87f-.35f*v+std::pow(std::max(0.f,k),.66f)*(.937f+cloth);
            float span=3.39f+.54f*std::sin(a+.74f)+.25f*std::cos(a*2);
            return shoulder+direction*((v-.5f)*span-.59f+.144f*std::cos(2*a+v))+
                   out*(forward*r)+up*(rise*r-.287f*sq(1-rise)*k);
        });
    }
    V grip{-14.54f,53.081f,6.247f},tip{-2.71f,85.f,1.149f};
    V blade=unit(tip-grip),edge=unit(cross(blade,z)),normal=cross(edge,blade);
    M sword{edge,blade,normal,grip};
    Builder hand("Grip and guard");
    hand.tube(-y*2.693f,y*1.67f,.373f,f.granite,14);
    hand.cone(-y*2.864f,-y*2.37f,.463f,.512f,f.steel,12);
    rounded(hand,{.523f,-.12f,0},{.928f,1.51f,.996f},mat,rz(-.09f));
    for(int i=0;i<4;++i){
        float h=.95f-i*.58f;
        loft(hand,y,{{{.68f,h,-.423f},.394f,.37f},{{-.41f,h,-.674f},.301f,.324f},
            {{-.799f,h-.09f,-.29f},.308f,.329f},{{-.729f,h-.08f,.354f},.29f,.309f},
            {{-.369f,h-.045f,.698f},.244f,.224f},{{.118f,h-.063f,.66f},.078f,.106f}},mat,12,17);
    }
    loft(hand,z,{{{.964f,-.09f,.591f},.489f,.457f},{{.626f,.574f,.894f},.366f,.333f},
        {{.041f,.837f,.906f},.319f,.31f},{{-.346f,.411f,.786f},.21f,.208f}},mat);
    hand.box(y*1.773f,{6.23f,.767f,1.23f},f.granite);
    hand.box(y*2.121f,{6.37f,.184f,1.317f},f.steel);
    for(int i=-2;i<=2;++i)hand.tube({i*1.164f,1.734f,.599f},{i*1.164f,1.734f,.722f},.173f,f.truss,8);
    float total=length(tip-grip);
    const V2 shape[]={{2.18f,1.29f},{2.97f,1.283f},{total-2.86f,.851f},{total-.53f,.324f},{total,.008f}};
    for(int k=1;k<5;++k){
        auto bladePoint=[&](int i,int j){
            V2 profile=shape[i];
            return V{profile.y*std::cos(pi*.5f*j),profile.x,profile.y*.293f*std::sin(pi*.5f*j)};};
        for(int i=0;i<4;++i)hand.quad(bladePoint(k-1,i),bladePoint(k-1,i+1),bladePoint(k,i+1),bladePoint(k,i),i%2?f.granite:f.flange);
    }
    b.append(hand.take(),sword);
}
}
void Site::monument(){
    U mound=s.group("Mamayev hill / The Motherland Calls",root,move(hill)*ry(-.223f));
    Builder base("Stone terrace");
    for(int i=0;i<5;++i){
        float r=21.9f-.58f*i;
        base.tube(y*(i*.148f-1.7f),y*(i*.148f+.12f),r,f.granite,64);
        base.tube(y*(i*.148f+.12f),y*(i*.148f+.149f),r,f.drift,64);
    }
    base.box({0,1.32f,-1.43f},{23.88f,1.49f,24.4f},f.granite);
    base.box({0,2.09f,-1.43f},{24.16f,.152f,24.69f},f.drift);
    for(int i=-8;i<=8;++i)base.box({i*1.391f,1.419f,10.811f},{.064f,1.21f,.098f},f.cut);
    add(base,mound);
    Builder stone("Windswept chiton"),figure("Sword and open hand"),head("Turned head");
    standing(stone,f);gesture(figure,f);call(head,f);
    for(auto* b:{&stone,&figure,&head})add(*b,mound,move(y*2.15f));
}
}
