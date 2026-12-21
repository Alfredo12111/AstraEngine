#include "studio_link.hpp"
#ifdef _WIN32
#include <windows.h>
#include <json.hpp>

namespace astra::shellipc {
namespace {
using J=nlohmann::json;
struct Pipe {
    HANDLE handle=INVALID_HANDLE_VALUE;
    std::string buffer,last;
    void close(){
        if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);
        handle=INVALID_HANDLE_VALUE;
    }
    ~Pipe(){close();}
    void lost(){close();interrupted=true;}
    void send(const J& message){
        if(!connected())return;
        auto line=message.dump(-1,' ',false,J::error_handler_t::replace)+"\n";
        DWORD count=0;
        if(line.size()>32768||!WriteFile(handle,line.data(),DWORD(line.size()),&count,nullptr)||count!=line.size())lost();
    }
};
Pipe pipe;
}
bool connected(){return pipe.handle!=INVALID_HANDLE_VALUE;}
void connect(const std::string& id) {
    if(id.size()!=32||id.find_first_not_of("0123456789abcdef")!=std::string::npos)
        throw std::runtime_error("Invalid local session identifier");
    auto name=std::string("\\\\.\\pipe\\Astra.Render.")+id;
    pipe.handle=CreateFileA(name.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
        SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION, nullptr);
    if(!connected())throw std::runtime_error("Astra is no longer listening for this session");
    pipe.send({{"event","hello"},{"pid",GetCurrentProcessId()},{"version",1}});
}
void event(const char* type,const std::string& detail) {
    if(connected())pipe.send({{"event",type},{"detail",detail.substr(0,4096)}});
}
std::string command() {
    if(!connected())return {};
    if(pipe.buffer.find('\n')==std::string::npos){
        DWORD waiting=0;
        if(!PeekNamedPipe(pipe.handle,nullptr,0,nullptr,&waiting,nullptr)){pipe.lost();return "stop";}
        if(!waiting)return {};
        char data[1024];DWORD n=0;
        if(!ReadFile(pipe.handle,data,std::min<DWORD>(1024,waiting),&n,nullptr)||!n){pipe.lost();return "stop";}
        pipe.buffer.append(data,n);
        if(pipe.buffer.size()>4096){pipe.lost();return "stop";}
    }
    auto end=pipe.buffer.find('\n');
    if(end==std::string::npos)return {};
    auto line=pipe.buffer.substr(0,end);
    pipe.buffer.erase(0,end+1);
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    return line;
}
void state(const Options& o,const std::string& camera,bool full,const std::string& power) {
    if(!connected())return;
    auto key=o.scene+'\n'+camera+'\n'+o.quality+(full?"F":"W")+(o.paused?"P":"R")+power;
    if(pipe.last==key)return;
    pipe.last=key;
    pipe.send({{"event","state"},{"scene",o.scene},{"camera",camera},{"quality",o.quality},
        {"paused",o.paused},{"fullscreen",full},{"power",power}});
}
void progress(int completed,int total){
    if(connected())pipe.send({{"event","progress"},{"completed",completed},{"total",total}});
}
}
#endif
