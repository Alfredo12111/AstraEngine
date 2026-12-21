#pragma once
#include "app.hpp"
namespace astra::shellipc {
// One private, local pipe per managed process. Only the frontend thread
// accesses it. A regular CLI session has no pipe and no control listener.
#ifdef _WIN32
void connect(const std::string& id);
bool connected();
void event(const char* type,const std::string& detail={});
std::string command();
void state(const Options&,const std::string& camera,bool full=false,const std::string& power={});
void progress(int completed,int total);
#else
inline void connect(const std::string&){throw std::runtime_error("Managed sessions require Windows");}
inline bool connected(){return false;}
inline void event(const char*,const std::string& ={}){}
inline std::string command(){return {};}
inline void state(const Options&,const std::string&,bool=false,const std::string& ={}){}
inline void progress(int,int){}
#endif
inline fs::path captureName(const Options& o){
    return o.captureDir/("astra-"+std::to_string(Clock::now().time_since_epoch().count())+".png");
}
}
