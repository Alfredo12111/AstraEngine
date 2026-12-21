#pragma once
#include "engine/core/path.hpp"
#include "engine/ascii/grid.hpp"
#include <json.hpp>
#include <unordered_set>
namespace astra::format {
using J=nlohmann::json;
inline void require(bool valid,const std::string& at,const std::string& message){
    if(!valid)throw std::runtime_error(at+": "+message);
}
inline J parse(const std::string& text,const std::string& label){
    try{
        return J::parse(text,[&](int depth,J::parse_event_t,J&){
            require(depth<48,label,"nesting exceeds 48 levels");return true;
        });
    }catch(const J::exception& e){throw std::runtime_error(label+": "+e.what());}
}
inline std::string load(const std::filesystem::path& file,Size limit=16<<20){
    auto bytes=readBytes(file,limit);return {bytes.begin(),bytes.end()};
}
inline void keys(const J& j,std::string at,std::initializer_list<std::string_view> allowed){
    require(j.is_object(),at,"expected object");
    for(auto it=j.begin();it!=j.end();++it)
        require(std::find(allowed.begin(),allowed.end(),it.key())!=allowed.end(),at+"/"+it.key(),"unknown property");
}
inline const J& array(const J& j,const char* key,Size max,const std::string& at="/"){
    static const auto empty=J::array();
    if(!j.contains(key))return empty;
    auto& value=j.at(key);
    require(value.is_array()&&value.size()<=max,at+key,"expected bounded array, max "+std::to_string(max));return value;
}
inline float real(const J& v,const std::string& at,float low=-1.e6f,float high=1.e6f){
    require(v.is_number(),at,"expected number");
    float n=v.get<float>();
    require(n>=low&&n<=high&&std::isfinite(n),at,"value outside ["+std::to_string(low)+", "+std::to_string(high)+"]");return n;
}
inline float num(const J& j,const char* key,float initial,const std::string& at,float low=-1.e6f,float high=1.e6f){
    return j.contains(key)?real(j.at(key),at+"/"+key,low,high):initial;
}
inline int integer(const J& j,const char* key,int init,const std::string& at,int low,int high){
    if(!j.contains(key))return init;
    auto& n=j.at(key);
    require(n.is_number_integer()&&n>=low&&n<=high,at+"/"+key,"expected integer in ["+std::to_string(low)+", "+std::to_string(high)+"]");
    return n.get<int>();
}
inline std::string string(const J& j,const char* key,std::string fallback,const std::string& at,bool needed=false){
    if(!j.contains(key)){require(!needed,at+"/"+key,"required");return fallback;}
    auto& value=j.at(key);
    require(value.is_string(),at+"/"+key,"expected text");
    auto s=value.get<std::string>();
    require((!needed||!s.empty())&&s.size()<=4096&&s.find('\0')==s.npos,at+"/"+key,"invalid string length or embedded NUL");return s;
}
inline bool boolean(const J& j,const char* key,bool initial,const std::string& at){
    if(!j.contains(key))return initial;
    require(j.at(key).is_boolean(),at+"/"+key,"expected Boolean");return j.at(key).get<bool>();
}
inline J vector(V v){return J::array({v.x,v.y,v.z});}
inline V vec(const J& j,const char* name,V fallback,const std::string& at,float low=-1.e6f,float high=1.e6f){
    if(!j.contains(name))return fallback;
    auto& a=j.at(name);
    auto where=at+"/"+name;
    require(a.is_array()&&a.size()==3,where,"expected [x,y,z]");
    return {real(a[0],where+"/0",low,high),real(a[1],where+"/1",low,high),real(a[2],where+"/2",low,high)};
}
inline J transform(M m){
    return {{"basis",J::array({vector(m.x),vector(m.y),vector(m.z)})},{"translation",vector(m.o)}};
}
inline M matrix(const J& j,const std::string& at){
    if(!j.contains("transform"))return {};
    auto& value=j.at("transform");std::string path=at+"/transform";
    keys(value,path,{"translation","basis","rotation","scale"});
    M result;
    if(value.contains("basis")){
        auto& a=value.at("basis");
        require(a.is_array()&&a.size()==3&&!value.contains("scale")&&!value.contains("rotation"),path,"basis needs three column vectors instead of rotation/scale");
        auto col=[&](int i){return vec(J{{"column",a[i]}},"column",{},path);};
        result={col(0),col(1),col(2),{}};
    }else{
        V r=vec(value,"rotation",{},path)*(pi/180.f);
        result=rz(r.z)*ry(r.y)*rx(r.x)*scale(vec(value,"scale",V(1),path,.0001f,1.e4f));
    }
    result.o=vec(value,"translation",{},path);
    require(std::abs(result.det())>1.e-13f,path,"singular transform");
    return result;
}
using paths::asPath;
using paths::utf8;
}
