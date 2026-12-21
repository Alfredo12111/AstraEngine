#include "engine/core/path.hpp"
#include "import.hpp"
#include "engine/geometry/builder.hpp"
#include "engine/ascii/grid.hpp"
#include <cgltf.h>
#include <charconv>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace astra {
namespace {
namespace fs=std::filesystem;
constexpr Size maxFile=128ull<<20,maxBuffer=192ull<<20,maxVertices=2'000'000,maxIndices=6'000'000;
void ensure(bool ok,std::string_view reason){
    if(!ok)throw std::runtime_error(std::string(reason));
}
void cancel(std::stop_token stop){ensure(!stop.stop_requested(),"Import cancelled");}
void append(Mesh& mesh,U a,U b,U c,U material){
    auto& v=mesh.vertices;
    ensure(a<v.size()&&b<v.size()&&c<v.size(),"Triangle index outside vertex array");
    V n=cross(v[b].p-v[a].p,v[c].p-v[a].p);
    if(len2(n)<1.e-21f)return;
    ensure(mesh.triangles.size()<maxIndices/3,"Triangle limit exceeded");
    mesh.triangles.push_back({a,b,c,material});
}
void completeNormals(Mesh& m){
    std::vector<V> acc(m.vertices.size());
    auto& v=m.vertices;
    for(auto& t:m.triangles){
        V n=cross(v[t.b].p-v[t.a].p,v[t.c].p-v[t.a].p);
        acc[t.a]+=n;acc[t.b]+=n;acc[t.c]+=n;
    }
    for(Size i=0;i<v.size();++i)if(len2(v[i].n)<1.e-14f)v[i].n=unit(acc[i]);
}
int index(std::string_view token,Size bound){
    int parsed=0;auto [end,err]=std::from_chars(token.data(),token.data()+token.size(),parsed);
    ensure(err==std::errc()&&end==token.data()+token.size()&&parsed!=0,"Invalid OBJ index");
    auto k=parsed>0?parsed-1:int(bound)+parsed;
    ensure(k>=0&&Size(k)<bound,"OBJ index out of range");return k;
}
V readV(std::istringstream& s){
    V v;ensure(bool(s>>v.x>>v.y>>v.z)&&valid(v),"Invalid position/normal");return v;
}
Mesh obj(const std::vector<unsigned char>& data,U surface,std::stop_token stop){
    std::istringstream file(std::string(data.begin(),data.end()));Mesh m;
    std::vector<V> p,n;std::vector<V2> tex;
    std::string line;int no=0;
    while(std::getline(file,line)){
        ++no;
        if((no&2047)==0)cancel(stop);
        try{
            ensure(line.size()<=1<<20,"Line length limit");
            std::istringstream in(line);std::string type;if(!(in>>type)||type.starts_with('#'))continue;
            if(type=="v")p.push_back(readV(in));
            if(type=="vn")n.push_back(unit(readV(in)));
            if(type=="vt"){V2 uv;ensure(bool(in>>uv.x>>uv.y),"Invalid UVs");tex.push_back(uv);}
            ensure(std::max({p.size(),n.size(),tex.size()})<=maxVertices,"Vertex limit");
            if(type!="f")continue;
            U start=U(m.vertices.size());std::string ref;
            while(in>>ref&&!ref.starts_with('#')){
                ensure(m.vertices.size()<maxVertices&&m.vertices.size()-start<4096,"Face or vertex limit");
                std::string_view item=ref;auto slash=item.find('/');
                Vertex v;v.p=p[index(item.substr(0,slash),p.size())];
                if(slash!=item.npos){
                    item.remove_prefix(slash+1);slash=item.find('/');
                    auto t=item.substr(0,slash);
                    if(!t.empty()){V2 uv=tex[index(t,tex.size())];v.u=uv.x;v.v=uv.y;}
                    if(slash!=item.npos&&slash+1<item.size())v.n=n[index(item.substr(slash+1),n.size())];
                }
                m.vertices.push_back(v);
            }
            ensure(m.vertices.size()>=start+3,"Face has fewer than 3 vertices");
            for(U k=start+2;k<m.vertices.size();++k)append(m,start,k-1,k,surface);
        }catch(const std::exception& e){throw std::runtime_error("OBJ line "+std::to_string(no)+": "+e.what());}
    }
    completeNormals(m);return m;
}
Mesh stl(const std::vector<unsigned char>& data,U surface,std::stop_token stop){
    Mesh m;U count=0;
    if(data.size()>=84)std::memcpy(&count,data.data()+80,4);
    auto triangle=[&](V a,V b,V c){
        U first=U(m.vertices.size());ensure(first+3<=maxVertices,"STL vertex limit");
        V normal=unit(cross(b-a,c-a));
        for(auto q:{a,b,c})m.vertices.push_back({q,0,normal});
        append(m,first,first+1,first+2,surface);
    };
    if(data.size()==84ull+50ull*count){
        for(U i=0;i<count;++i){
            if(i%4096==0)cancel(stop);
            V p[3];std::memcpy(p,data.data()+84+50*i+12,36);
            triangle(p[0],p[1],p[2]);
        }
    }else{
        std::istringstream file(std::string(data.begin(),data.end()));std::string token;
        ensure(bool(file>>token)&&token=="solid","STL header or binary length");
        V p[3];int i=0;
        while(file>>token){
            if(token=="vertex"){
                p[i++]=readV(file);
                if(i==3){triangle(p[0],p[1],p[2]);i=0;if(m.triangles.size()%2048==0)cancel(stop);}
            }
        }
        ensure(i==0,"Incomplete STL triangle");
    }
    return m;
}
// cgltf receives a bounded local byte source. No external image files are
// decoded. Relative buffers are resolved below the model directory only.
struct Budget {
    Size used=0;
    fs::path base;
    static void* allocate(void* user,Size n){
        auto& budget=*static_cast<Budget*>(user);
        if(n>(320ull<<20)-budget.used)return nullptr;
        budget.used+=n;return std::malloc(std::max(n,Size(1)));
    }
    static void release(void*,void* p){std::free(p);}
    static cgltf_result read(const cgltf_memory_options* mem,const cgltf_file_options* file,const char* path,Size* size,void** data){
        try{
            const auto& base=static_cast<Budget*>(file->user_data)->base;
            fs::path rel=fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(path)));
            if(rel.has_root_path()||paths::utf8(rel).find(':')!=std::string::npos)return cgltf_result_io_error;
            fs::path actual=fs::canonical(base/rel);
            auto inside=actual.lexically_relative(base);
            if(inside.empty()||*inside.begin()==".."||!fs::is_regular_file(actual))return cgltf_result_io_error;
            if(!*size||*size>maxBuffer||fs::file_size(actual)<*size)return cgltf_result_data_too_short;
            std::ifstream in(actual,std::ios::binary);
            auto ptr=mem->alloc_func(mem->user_data,*size);
            if(!ptr)return cgltf_result_out_of_memory;
            if(!in.read(static_cast<char*>(ptr),std::streamsize(*size))){
                mem->free_func(mem->user_data,ptr);return cgltf_result_io_error;
            }
            *data=ptr;return cgltf_result_success;
        }catch(...){return cgltf_result_io_error;}
    }
    static void discard(const cgltf_memory_options* mem,const cgltf_file_options*,void* ptr){mem->free_func(mem->user_data,ptr);}
};
V take3(const float* f){return {f[0],f[1],f[2]};}
void validRanges(const cgltf_data& d){
    ensure(d.nodes_count<=32768&&d.meshes_count<=2048&&d.materials_count<=8192&&d.buffers_count<=512,"glTF entity limit");
    Size total=0;
    for(Size i=0;i<d.buffers_count;++i){
        const auto& b=d.buffers[i];ensure(b.size>0&&b.size<=maxBuffer-total,"glTF buffer budget exceeded");total+=b.size;
        if(b.uri&&std::string_view(b.uri).starts_with("data:")){
            auto start=std::strchr(b.uri,',');
            ensure(start&&std::strlen(start+1)>=(b.size*8+5)/6,"Truncated data URI");
        }
    }
    for(Size i=0;i<d.buffer_views_count;++i){
        const auto& v=d.buffer_views[i];
        ensure(!v.has_meshopt_compression,"Compressed meshopt buffers require decompression before import");
        ensure(v.buffer&&v.offset<=v.buffer->size&&v.size<=v.buffer->size-v.offset&&v.stride<=4096,"glTF bufferView out of range");
    }
    for(Size i=0;i<d.accessors_count;++i){
        const auto& a=d.accessors[i];
        ensure(!a.is_sparse,"Sparse accessors must be expanded before import");
        ensure(a.buffer_view&&a.count>0&&a.count<=maxIndices&&a.stride>0&&a.stride<=4096,"Invalid accessor range");
        Size stride=cgltf_calc_size(a.type,a.component_type);
        ensure(stride&&stride<=a.stride&&a.offset<=a.buffer_view->size&&
               a.stride*(a.count-1)+stride<=a.buffer_view->size-a.offset,"Truncated glTF accessor");
    }
    for(Size i=0;i<d.nodes_count;++i){
        auto p=d.nodes+i;
        for(int n=0;p;++n,p=p->parent)ensure(n<128,"Cyclic or overly deep node tree");
    }
}
Model gltf(Scene& s,const fs::path& path,const std::vector<unsigned char>& data,std::string name,U fallback,std::stop_token stop){
    Budget budget{0,fs::canonical(fs::absolute(path).parent_path())};
    cgltf_options options{};options.memory={Budget::allocate,Budget::release,&budget};options.file={Budget::read,Budget::discard,&budget};
    cgltf_data* ptr=nullptr;
    auto status=[](cgltf_result result,const char* operation){
        if(result!=cgltf_result_success)throw std::runtime_error("glTF "+std::string(operation)+" failed, cgltf result "+std::to_string(int(result)));
    };
    status(cgltf_parse(&options,data.data(),data.size(),&ptr),"parse");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(ptr,cgltf_free);
    auto& d=*ptr;validRanges(d);cancel(stop);
    status(cgltf_load_buffers(&options,&d,"scene.gltf"),"buffer load");
    status(cgltf_validate(&d),"validation");
    std::vector<U> materials;
    for(Size i=0;i<d.materials_count;++i){
        auto& mat=d.materials[i];auto& p=mat.pbr_metallic_roughness;
        std::string label=name+"/"+(mat.name?mat.name:"surface")+" "+std::to_string(i);
        float boost=mat.has_emissive_strength?mat.emissive_strength.emissive_strength:1;
        materials.push_back(s.surface({label,take3(p.base_color_factor),p.roughness_factor,
            take3(mat.emissive_factor)*boost,p.metallic_factor}));
    }
    std::vector<std::vector<U>> meshes(d.meshes_count);
    Size vertices=0,indices=0;
    for(Size k=0;k<d.meshes_count;++k){
        auto& src=d.meshes[k];
        for(Size j=0;j<src.primitives_count;++j){
            cancel(stop);
            auto& prim=src.primitives[j];
            ensure(!prim.has_draco_mesh_compression,"Draco mesh needs decompression before import");
            ensure(prim.type==cgltf_primitive_type_triangles,"Only glTF triangle primitives are supported");
            auto attribute=[&](cgltf_attribute_type type){return cgltf_find_accessor(&prim,type,0);};
            auto position=attribute(cgltf_attribute_type_position),normal=attribute(cgltf_attribute_type_normal);
            auto uv=attribute(cgltf_attribute_type_texcoord),tangentData=attribute(cgltf_attribute_type_tangent);
            ensure(position&&position->type==cgltf_type_vec3,"glTF POSITION must be VEC3");
            auto check=[&](const cgltf_accessor* v,cgltf_type t){ensure(!v||(v->type==t&&v->count==position->count),"Invalid glTF attribute");};
            check(normal,cgltf_type_vec3);check(uv,cgltf_type_vec2);check(tangentData,cgltf_type_vec4);
            Size n=prim.indices?prim.indices->count:position->count;
            vertices+=position->count;indices+=n;
            ensure(vertices<=maxVertices&&indices<=maxIndices&&n%3==0,"Vertex or index count out of range");
            Mesh mesh;mesh.name=name+"/"+(src.name?src.name:std::to_string(k))+"/"+std::to_string(j);
            mesh.vertices.reserve(position->count);mesh.triangles.reserve(n/3);
            auto read=[](const cgltf_accessor* accessor,Size i){
                float tmp[4]{};
                if(accessor)ensure(cgltf_accessor_read_float(accessor,i,tmp,4),"Attribute read failed");
                return F4(take3(tmp),tmp[3]);
            };
            for(Size i=0;i<position->count;++i){
                if(i%16384==0)cancel(stop);
                auto t=read(uv,i);
                mesh.vertices.push_back({read(position,i).xyz,t.xyz.x,read(normal,i).xyz,t.xyz.y,read(tangentData,i)});
            }
            U mat=prim.material?materials.at(cgltf_material_index(&d,prim.material)):fallback;
            auto idx=[&](Size i){return U(prim.indices?cgltf_accessor_read_index(prim.indices,i):i);};
            for(Size i=0;i<n;i+=3)append(mesh,idx(i),idx(i+1),idx(i+2),mat);
            if(!mesh.triangles.empty()){
                completeNormals(mesh);
                meshes[k].push_back(s.asset(std::move(mesh)));
            }
        }
    }
    Model model;std::unordered_set<const cgltf_node*> roots;
    if(d.scene)for(Size i=0;i<d.scene->nodes_count;++i)roots.insert(d.scene->nodes[i]);
    for(Size j=0;j<d.nodes_count;++j){
        auto& node=d.nodes[j];if(!node.mesh)continue;
        auto root=&node;while(root->parent)root=root->parent;
        if(!roots.empty()&&!roots.contains(root))continue;
        float frame[16];cgltf_node_transform_world(&node,frame);
        M transform{take3(frame),take3(frame+4),take3(frame+8),take3(frame+12)};
        for(auto i:meshes.at(cgltf_mesh_index(&d,node.mesh))){
            ensure(model.parts.size()<65536,"glTF instance limit");
            model.parts.push_back({i,transform,node.name?node.name:s.meshes[i].name});
        }
    }
    if(!d.nodes_count)for(auto& list:meshes)for(auto i:list)model.parts.push_back({i,{},s.meshes[i].name});
    ensure(!model.parts.empty(),"No drawable glTF primitives");return model;
}
}
Model importModel(Scene& scene,const std::filesystem::path& file,std::string name,std::stop_token stop){
    try{
        cancel(stop);
        std::string ext=paths::utf8(file.extension());for(char& ch:ext)ch=char(std::tolower(static_cast<unsigned char>(ch)));
        auto data=readBytes(file,maxFile);ensure(!data.empty(),"Empty model");
        U fallback=scene.surface({name+"/default",V(.59f),.52f});
        if(ext==".gltf"||ext==".glb")return gltf(scene,file,data,name,fallback,stop);
        ensure(ext==".obj"||ext==".stl","Expected GLB, glTF, OBJ or STL");
        auto mesh=ext==".obj"?obj(data,fallback,stop):stl(data,fallback,stop);
        ensure(!mesh.triangles.empty(),"No nondegenerate triangles");
        mesh.name=name;return {{{scene.asset(std::move(mesh)),{},name}}};
    }catch(const std::exception& e){throw std::runtime_error(paths::utf8(file)+": "+e.what());}
}
void addOverview(Scene& s,std::string id){
    Pose pose;pose.evaluate(s,View({},60,32,1.8f),0,-1,true,1,true);Aabb box;
    for(auto& d:pose.draws)box.expand(d.bounds);
    ensure(!pose.draws.empty(),"Nothing to frame");
    V center=box.center();float radius=std::max(.025f,length(box.size())*.5f);
    Path path;path.id=std::move(id);path.title="Orbit";path.seconds=28;
    for(int i=0;i<16;++i){
        float a=tau*i/16+.39f;
        path.keys.push_back({center+V{std::sin(a),.41f,std::cos(a)}*(2.48f*radius),center,{0,1,0},47});
    }
    path.prepare();s.paths.push_back(std::move(path));
}
Scene standalone(const std::filesystem::path& file,std::stop_token stop){
    Scene s;s.name=paths::utf8(file.stem());auto model=importModel(s,file,s.name,stop);
    for(auto& part:model.parts)s.place(part.mesh,part.local,0,none,part.name);
    s.lights.push_back({"Key",LightKind::Sun,V(5),{},unit({.75f,-.74f,-.68f})});
    s.sky=V(.13f);addOverview(s);s.assignIds();s.validate();return s;
}
}
