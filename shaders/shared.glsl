#extension GL_EXT_ray_query : require
layout(local_size_x=64, local_size_y=1, local_size_z=1) in;
const float PI = 3.14159265358979323846;
const float TAU = PI*2;
const uint NONE = 0xffffffffu;
const float FAR = 1.e7;
struct Air {vec4 medium;vec4 clock;vec4 weather;vec4 light;vec4 terrain;vec4 stack;vec4 travel;vec4 trail[3];};
#ifdef ASTRA_OPTICS
struct WaterFrame {
    vec4 optics,vapour,budget,bounds,levels,swell,capillary,stream,drift;
    vec4 openings[6];
    vec4 impacts[10];
    vec4 springs[4],packets[4];
};
#endif
struct CameraData {vec4 eye;vec4 right;vec4 up;vec4 forward;};
struct Vertex {vec4 pos;vec4 n;vec4 tangent;};
struct InstanceData {vec4 inv[3];vec4 prev[3];uvec4 meta;vec4 tint;};
struct MaterialData {vec4 albedo;vec4 emission;vec4 more;};
struct LightData {vec4 position;vec4 direction;vec4 power;vec4 probability;uvec4 data;};
struct Probe {
    vec4 radiance;vec4 normal;vec4 albedo;vec4 emission;vec4 motion;uvec4 tag;
    vec4 moments;
};
struct Feature {
    vec4 radiance;vec4 normal;vec4 albedo;vec4 emission;vec4 motion;uvec4 tag;
    float pattern[12];
};
struct Glyph {vec4 base;vec4 direction;float mask[12];};
layout(set=0,binding=0) uniform accelerationStructureEXT world;
layout(set=0,binding=1,std430) readonly buffer Params {
    CameraData camera;CameraData last;
    uvec4 grid; // cols, rows, sample strata, spp
    uvec4 control; // integrator, bounces, local samples, options
    uvec4 seeds; // scene, renderer, frame, glyph count
    uvec4 counts; // suns, lights, palette, mapper
    vec4 env; // sky radiance, stars
    vec4 lightScale; // sun, sky, AO distance, relative error
    vec4 mapping; // exposure, contrast, edges, glow
    vec4 reuse; // history fraction and glyph stability
    Air air;
#ifdef ASTRA_OPTICS
    WaterFrame water;
#endif
} p;
layout(set=0,binding=2,std430) readonly buffer Vertices {Vertex vertices[];};
layout(set=0,binding=3,std430) readonly buffer Triangles {uvec4 triangles[];};
layout(set=0,binding=4,std430) readonly buffer Instances {InstanceData objects[];};
layout(set=0,binding=5,std430) readonly buffer Materials {MaterialData materials[];};
layout(set=0,binding=6,std430) readonly buffer Lights {LightData lights[];};
layout(set=0,binding=7,std430) buffer Probes {Probe probes[];};
layout(set=0,binding=8,std430) buffer Current {Feature features[];};
layout(set=0,binding=9,std430) readonly buffer History {Feature history[];};
layout(set=0,binding=10,std430) readonly buffer Type {Glyph dict[94];uint ramp[256];};
layout(set=0,binding=11,std430) writeonly buffer Text {uint cells[];};
layout(set=0,binding=12,std430) readonly buffer Previous {uint oldCells[];};
layout(set=0,binding=13,std430) buffer Statistics {uint rays,primary,hits,secondary;uint raysHigh,secondaryHigh,pad0,pad1;} stats;
layout(push_constant) uniform Range {uint first;uint end;uint startPath;uint endPath;} work;
bool option(uint flag){return (p.control.w&flag)!=0u;}
float sq(float x){return x*x;}
float sat(float x){return clamp(x,0,1);}
float peak(vec3 v){return max(v.x,max(v.y,v.z));}
float luma(vec3 v){return dot(v,vec3(.2126,.7152,.0722));}
vec3 safeUnit(vec3 v,vec3 alt){float d=dot(v,v);return d>1.e-20?v*inversesqrt(d):alt;}
uint hash32(uint h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);}
float randomFloat(uint key){return float(hash32(key)>>8)*(1./16777216.);}
float nextF(inout uint key){key+=0x9e3779b9u;return randomFloat(key);}
vec3 tangent(vec3 n){return normalize(cross(abs(n.z)<.92?vec3(0,0,1):vec3(0,1,0),n));}
vec3 hemi(inout uint key,vec3 n){
    float a=nextF(key)*TAU;
    float v=nextF(key);
    vec3 x=tangent(n),y=cross(n,x);
    return (x*cos(a)+y*sin(a))*sqrt(v)+n*sqrt(1-v);
}
vec2 strata(uint n){float nx=n==12u?3:n>=4u?2:1;return vec2(nx,float(n)/nx);}
vec2 sampleUV(uint k,vec2 offset){
    vec2 s=strata(p.grid.z);
    return (vec2(k%uint(s.x),k/uint(s.x))+offset)/s;
}
uint coord(vec2 pos){return uint(pos.y)*p.grid.x+uint(pos.x);}
vec2 pixel(uint id){return vec2(id%p.grid.x,id/p.grid.x);}
vec3 projectPrev(vec3 point){
    vec3 v=point-p.last.eye.xyz;
    float z=dot(v,p.last.forward.xyz);
    float k=p.last.eye.w>0?1.:1./max(z,1.e-6);
    return vec3((.5+vec2(dot(v,p.last.right.xyz)/p.last.right.w,-dot(v,p.last.up.xyz)/p.last.up.w)*(.5*k))*vec2(p.grid.xy),z);
}
vec3 pointOf(vec4 m[3],vec3 pt){
    vec4 v=vec4(pt,1);
    return vec3(dot(m[0],v),dot(m[1],v),dot(m[2],v));
}
