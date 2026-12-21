#include "engine/assets/import.hpp"
#include "engine/ascii/grid.hpp"
#include <iostream>
#include <cstring>
using namespace astra;
namespace fs=std::filesystem;
void require(bool ok,const char* action){if(!ok)throw std::runtime_error(action);}
void reject(fs::path path){
    try{standalone(path);}catch(const std::exception& e){std::cout<<"Rejected "<<e.what()<<"\n";return;}
    throw std::runtime_error("Malformed model accepted: "+path.string());
}
int main()try{
    auto dir=fs::current_path()/"fixtures";fs::create_directories(dir);
    std::string json=R"({
        "asset":{"version":"2.0"},
        "buffers":[{"uri":"test.bin","byteLength":36}],
        "bufferViews":[{"buffer":0,"byteLength":36}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],
        "materials":[{"name":"silver","pbrMetallicRoughness":{"baseColorFactor":[0.75,0.6,0.3,1],"metallicFactor":0.3,"roughnessFactor":0.4}}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],
        "nodes":[{"translation":[1,2,3],"children":[1,2]},{"mesh":0,"translation":[2,0,-1]},{"mesh":0,"scale":[2,1,1]}],
        "scenes":[{"nodes":[0]}],"scene":0
    })";
    float triangle[9]={0,0,0,1,0,0,0,1,0};
    auto file=dir/"triangle.gltf";textWrite(file,json);
    binaryWrite(dir/"test.bin",{reinterpret_cast<const unsigned char*>(triangle),36});
    auto scene=standalone(file);
    require(scene.objects.size()==2&&scene.meshes.size()==1,"glTF instances");
    require(length(scene.objects[0].local.o-V{3,2,2})<.0001f&&scene.objects[1].local.x.x==2,"glTF hierarchy");
    auto surface=scene.meshes[0].triangles[0].material;
    require(std::abs(scene.materials[surface].metal-.3f)<.0001f&&scene.materials[surface].albedo.x==.75f,"glTF PBR");
    json.erase(json.find(R"("uri":"test.bin",)"),17);
    while(json.size()%4)json+=' ';
    std::vector<unsigned char> bin;
    auto word=[&](U v){for(int i=0;i<32;i+=8)bin.push_back(static_cast<unsigned char>(v>>i));};
    word(0x46546c67u);word(2);word(U(json.size())+64);word(U(json.size()));word(0x4e4f534a);
    bin.insert(bin.end(),json.begin(),json.end());word(36);word(0x004e4942);
    auto start=reinterpret_cast<const unsigned char*>(triangle);bin.insert(bin.end(),start,start+36);
    binaryWrite(dir/"triangle.glb",bin);require(standalone(dir/"triangle.glb").objects.size()==2,"GLB nodes");
    bin.resize(18);binaryWrite(dir/"invalid.glb",bin);reject(dir/"invalid.glb");
    textWrite(dir/"test.bin","no");reject(file);
    textWrite(dir/"bad.gltf",R"({"asset":{"version":"2.0"},"buffers":[{"uri":"absent.bin","byteLength":64}]})");
    reject(dir/"bad.gltf");
    file=dir/"quad.obj";textWrite(file,"v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf -4 -3 -2 -1\n");
    auto quad=standalone(file);require(quad.triangleCount()==2&&quad.meshes[0].vertices[1].n.z>.999f,"OBJ");
    textWrite(dir/"bad.obj","v 0 0 0\nf 1 2 3\n");reject(dir/"bad.obj");
    textWrite(dir/"tri.stl","solid t\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid\n");
    require(standalone(dir/"tri.stl").triangleCount()==1,"STL");
    bin.assign(134,0);bin[80]=1;std::memcpy(bin.data()+96,triangle,36);
    binaryWrite(dir/"binary.stl",bin);require(standalone(dir/"binary.stl").triangleCount()==1,"Binary STL");
    std::cout<<"Asset tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
