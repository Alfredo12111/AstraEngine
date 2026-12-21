#include "site.hpp"
namespace astra::north {
Finishes::Finishes(Scene& s,float lamps){
    auto paint=[&](std::string name,float diffuse,float rough,float metal,Finish finish,float variation=0.f,V emission=V{}){
        return s.surface({name,V(diffuse),rough,emission,metal,variation,0,1.5f,finish});
    };
    using enum Finish;
    bank=paint("Wind-packed basin",.85f,.91f,.026f,Snowfield);
    snow=paint("Dry snow",.88f,.92f,.02f,Powder);
    drift=paint("Wind crust",.7f,.85f,.02f,Powder);
    slush=paint("Frozen slush",.27f,.42f,.09f,Tarmac);
    plough=paint("Packed ruts",.42f,.59f,.07f,Tarmac);
    earth=paint("Brown earth",.077f,.95f,0,Bark);
    tar=paint("Tar membrane",.034f,.85f,.06f,Tarmac);
    lichen=paint("Frosted moss",.212f,.84f,.01f,Needles);
    pine=paint("Spruce",.071f,.94f,.01f,Needles);
    bough=paint("Scots pine",.113f,.85f,.02f,Needles);
    twig=paint("Stripped bark",.104f,.88f,0,Bark);
    birch=paint("Birch paper",.47f,.83f,0,Bark);
    bolt=paint("Tinned fasteners",.47f,.29f,.62f,Plain);
    steel=paint("Galvanized",.31f,.43f,.57f,Iron);
    truss=paint("Lattice paint",.204f,.65f,.28f,Iron);
    flange=paint("Cold rolled",.138f,.52f,.48f,Iron);
    cast=paint("Cast iron",.08f,.8f,.25f,Iron);
    oxide=paint("Rust scale",.098f,.96f,.05f,Iron);
    pipe=paint("Lagging",.48f,.62f,.24f,Enamel);
    white=paint("Ice bloom",.772f,.55f,.13f,Rime);
    cream=paint("Faded enamel",.49f,.67f,.24f,Enamel);
    cold=paint("Primer",.327f,.55f,.31f,Enamel);
    dark=paint("Mastic",.038f,.55f,.12f,Plain);
    black=paint("Carbon",.009f,.8f,.03f,Plain);
    lamp=paint("Service light",.85f,.5f,.04f,Plain,0,V(2.55f*lamps));
    glow=paint("Office light",.43f,.5f,.04f,Plain,0,V(.463f*lamps));
    beacon=paint("Obstruction glass",.061f,.28f,.07f,Lens,0,V{5.8f,.058f,.035f}*lamps);
    glass=paint("Smoke glass",.035f,.224f,.49f,Glass);
    pane=paint("Silver glass",.204f,.29f,.51f,Glass);
    stone=paint("Form concrete",.269f,.86f,.01f,Cement);
    cut=paint("Cast joint",.12f,.9f,.01f,Cement);
    shutter=paint("Cast shutter",.353f,.86f,.01f,Cement);
    sill=paint("Facing",.44f,.82f,.02f,Cement);
    plinth=paint("Copings",.303f,.82f,.08f,Limestone);
    granite=paint("Granite",.107f,.55f,.13f,Limestone);
    statue=paint("Mamayev concrete",.185f,.91f,.01f,Limestone);
    for(U i=0;i<panel.size();++i)
        panel[i]=paint("Duralumin "+std::to_string(i+1),.331f+i*.073f,.356f+(i*5%7)*.036f,.42f,Aluminium);
}
Site::Site(Scene& scene,const Generator& gen,std::stop_token token):s(scene),g(gen),stop(token),f(scene,g.lights){
    s.name="RT-64 / Soviet Brutalist Observatory";
    s.seed=g.seed;s.sky=V(.36f);s.speed=g.speed;s.climate.enabled=true;s.metres=g.scale;
    s.climate.cloudBase=263;s.climate.fog=1.37f;s.climate.snow=.74f;s.climate.wind=.82f;s.terrain={27,221,101};
    root=s.group("Northern reserve",0,scale(V(g.scale)));
    foundation=s.group("RT-64",root,move(station));
    // The axes meet at the centre of the trunnion shaft. The tower and
    // pinion walk remain stationary, the yoke rides the upper slew race.
    Motion pan;pan.duration=264;pan.driver=Driver::Tracking;
    for(auto [t,r]:std::array<V2,8>{{{0,0},{.14f,0},{.262f,3.8f},{.39f,3.8f},{.54f,-1.7f},{.72f,-1.7f},{.78f,0},{.9f,0}}})
        pan.track.push_back({t,{},y*radians(r)});
    yaw=s.group("Azimuth carriage",foundation,ry(radians(azimuth)),pan);
    Motion pitch;pitch.duration=213;pitch.driver=Driver::Tracking;
    for(auto [t,r]:std::array<V2,6>{{{0,0},{.247f,0},{.4f,3.3f},{.69f,3.3f},{.815f,0},{.93f,0}}})
        pitch.track.push_back({t,{},-x*radians(r)});
    tilt=s.group("Elevation",yaw,move(y*axis)*rx(-radians(altitude)),pitch);
    s.lights.push_back({"Filtered sun",LightKind::Sun,V(4.68f),{},-unit(V{.94f,.43f,-.093f}),.118f});
    s.lights.push_back({"Western sky",LightKind::Sun,V(1.449f),{},-unit(V{-.53f,.38f,.85f}),.39f});
}
void Site::obstruction(U parent,V p,float size,float offset,int cycles){
    Builder housing("Porcelain lantern base");
    housing.cone({0,-.52f,0},{0,-.115f,0},.115f,.168f,f.cast,8);
    housing.tube(-y*.15f,-y*.08f,.205f,f.bolt,10);
    housing.tube(y*.16f,y*.205f,.155f,f.cast,10);
    M tr=move(p)*scale(V(size));add(housing,parent,tr);
    Builder bulb("Fresnel obstruction lamp");
    bulb.ball({0,.025f,0},.188f,f.beacon,10,7);
    auto& o=s.objects[add(bulb,parent,tr)];
    o.obstruction=true;o.pulse=.975f;o.pulseOffset=offset;o.pulseCycles=cycles;
}
void Site::cameras(){
    auto cam=[&](V eye,V target,float fov){return Camera{eye*g.scale,target*g.scale,y,fov};};
    auto path=[&](const char* id,const char* name,std::initializer_list<Camera> keys,float seconds=120,bool closed=true){
        s.paths.push_back({id,name,keys,seconds,closed,{}});s.paths.back().prepare();
    };
    Camera hero=cam({0,5.8f,139},{5,32,0},42);
    path("winter","The long winter", {hero},300);
    path("wallpaper","Winter watch / fixed", {hero},120);
    path("aperture","First light on the aperture",{cam({56,49,64},station+V{12,42,8},46)});
    path("trellis","In the lee of the reflector",{cam({-91,24,31},station+V{8,39,2},56)});
    path("trunnion","The elevation works",{cam({-56,33,22},station+V{0,31,0},39)});
    path("receiver","At the Cassegrain focus",{cam({10.4f,54.2f,18.7f},station+V{23.6f,51,14.4f},43)});
    path("motherland","The call / south steps",{cam(hill+V{12,8,114},hill+V{0,40,0},44)});
    path("portrait","The call / detail",{cam(hill+V{10,46.9f,22},hill+V{.4f,50.32f,0},27)});
    path("duga","The sleeping array",{cam(field+V{174,34,285},field+V{8,59,0},38)});
    path("cages","Above the maintenance gallery",{cam(field+V{61,112,47},field+V{-56,102,13},60)});
    M line=move(field)*ry(-.196f);
    V below=line.point({69,0,16.4f});
    below.y=survey(below.x,below.z)+1.71f;
    path("bents","Under the high span",{cam(below,line.point({26,24,5}),59)});
    path("footings","The snow line",{cam({-178.5f,10.7f,-278.4f},{-226,12,-299},59)});
    path("passing","High passage",{cam({39,31,139},{26,70,-55},36)});
    auto mounted=[&](V a,V b,float fov){
        Camera c=cam(a,b,fov);c.inspection=passage;return c;
    };
    V centre{62,258,-379};
    path("formation","Through the scud / formation study",{
        mounted({35,91,-101},centre,34),mounted({-15,125,-89},centre,36),
        mounted({37,135,-66},centre,36),mounted({85,108,-99},centre,35)},60);
    V craft{141,257,-353};
    path("turboprop","Above the deck / airframe study",{
        mounted({177,263,-303},craft,35),mounted({206,262,-375},craft,43),
        mounted({146,281,-407},craft,40),mounted({84,293,-378},craft,39),
        mounted({85,261,-328},craft,46),mounted({139,224,-296},craft,39)},60);
    path("laboratory","After the shift",{cam({10.2f,1.5f,.81f},{-2.2f,5.1f,-5.66f},64)});
    path("reserve","Reserve 12 / abandoned silos",{cam({92,13,-44},{63,2,-86},44)});
    path("perimeter","The last watch",{cam({73,1.62f,-42},{75,10.11f,-76},54)});
    path("closure","Years beneath the frost",{cam({69,8,-70},{62,1,-83},38)});
    path("checkpoint","Lifting the gate",{cam({-6,1.76f,39},{-13,5,21},52)});
    path("motorpool","Return from the field",{cam({-22.85f,1.48f,20.105f},{-26.35f,1.17f,15.5f},39)});
    path("road","Access road",{cam({-7.61f,1.855f,113},{-11,32,0},49)});
    path("boiler","Wind from the west",{cam({52,22,28},{17,28,-16},49)});
    path("overlook","A survey of the basin",{cam({149,121,225},{-22,46,-49},39)});
    path("patrol","Beyond the western laboratory",{cam({-75,6.3f,22},{-35,24,7},61)});
    // Optional arc-length tours. The fixed winter plate remains the default.
    // Keep the open dollies distinct from the two continuous circular paths.
    path("rounds","The last round / on foot",{
        cam({10.2f,1.5f,.81f},{-2.2f,5.1f,-5.66f},64),
        cam({6.6f,1.64f,1.03f},{-.4f,4.1f,-6.43f},62),
        cam({2.46f,1.65f,.93f},{1.51f,4.38f,-6.9f},64),
        cam({-2.f,1.77f,1.16f},{2.47f,5.49f,-6.43f},62),
        cam({-6.93f,1.74f,1.37f},{2.74f,4.82f,-6.34f},55)},44,false);
    path("drift","An ascent along the curtain",{
        cam({-178.5f,10.7f,-278.4f},{-226,12,-299},59),
        cam(line.point({71,21,24}),line.point({26,33,6}),62),
        cam(line.point({72,51,29}),line.point({18,66,7}),60),
        cam(line.point({68,92,32}),line.point({-5,101,9}),58),
        cam(line.point({63,125,37}),line.point({-29,103,11}),54),
        cam(line.point({54,166,29}),line.point({-75,98,3}),57)},79,false);
    path("barrow","A turn on the hill",{
        cam(hill+V{64,20,99},hill+y*42,46),
        cam(hill+V{29,11,111},hill+y*41,46),
        cam(hill+V{-14,9,105},hill+y*41,49),
        cam(hill+V{-61,18,97},hill+y*41.5f,47),
        cam(hill+V{-96,45,75},hill+y*44,48)},83,false);
    path("approach","Approach through the birches",{
        cam({5.86f,10.13f,145},{3,32,0},42),cam({-2,7.38f,135},{-4,32,2},42),
        cam({-5.14f,2.88f,109},{-14,33,4},47),cam({1.7f,6.3f,91},{-19,33,4},51),
        cam({10,13,102},{-8,33,4},47),cam({9,11,131},{2,33,3},42)},98);
    path("assembly","An arc around the instrument",{
        cam({1,14,102},{-18,33,4},46),cam({-31,31,99},{-21,36,0},43),cam({-67,38,80},{-18,33,4},47),
        cam({-101,36,14},{-19,35,2},52),cam({-88,58,-64},{-18,37,2},48),
        cam({-8,71,-77},{-17,33,2},48),cam({62,73,-17},{-15,32,2},46),
        cam({66,46,54},{-18,31,0},44),cam({31,32,96},{-21,34,2},43)},180);
}
}
namespace astra {
Scene observatory(const Generator& g,std::stop_token token){
    if(!std::isfinite(g.scale)||g.scale<.125f||g.scale>8||!(g.forest>=.05f&&g.forest<=2)||g.detail<0||g.detail>2)
        throw std::runtime_error("Invalid reserve dimensions");
    Scene scene;north::Site site(scene,g,token);
    site.bearings();site.reflector();
    site.land();
    site.forest();
    site.monument();
    site.array();
    site.aircraft();
    site.works();
    site.cemetery();
    site.utilities();
    site.van();
    site.cameras();site.check();scene.assignIds();scene.validate();return scene;
}
}
