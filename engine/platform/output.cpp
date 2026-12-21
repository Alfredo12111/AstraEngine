#include "engine/core/path.hpp"
#include "output.hpp"
#include "engine/ascii/grid.hpp"
#include <atomic>
#include <chrono>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
namespace astra {
namespace fs=std::filesystem;
Destination::Destination(const fs::path& file,bool overwrite):target(file),replace(overwrite){
    if(file.empty()||!file.has_filename())throw std::runtime_error("Set an output file");
    if(fs::exists(file)&&(!overwrite||!fs::is_regular_file(file)))
        throw std::runtime_error("Refusing to overwrite "+paths::utf8(file)+" (use --overwrite for regular files)");
    if(file.has_parent_path())fs::create_directories(file.parent_path());
    static std::atomic<unsigned> counter{0};
    using namespace std::chrono;
#ifdef _WIN32
    auto pid=GetCurrentProcessId();
#else
    auto pid=getpid();
#endif
    fs::path name=file.stem();
    name+=".partial-"+std::to_string(pid)+"-"+std::to_string(steady_clock::now().time_since_epoch().count())+"-"+std::to_string(counter++);
    name+=file.extension();
    temporary=file.parent_path()/name;
    if(fs::exists(temporary))throw std::runtime_error("Temporary name in use");
}
Destination::~Destination(){
    if(!committed){std::error_code ignore;fs::remove(temporary,ignore);}
}
void Destination::commit(){
    if(!fs::is_regular_file(temporary)||!fs::file_size(temporary))throw std::runtime_error("Export did not produce data");
#ifdef _WIN32
    if(!MoveFileExW(temporary.c_str(),target.c_str(),replace?MOVEFILE_REPLACE_EXISTING:0))
        throw std::system_error(int(GetLastError()),std::system_category(),"Cannot publish "+paths::utf8(target));
#else
    if(replace)fs::rename(temporary,target);
    else{fs::create_hard_link(temporary,target);fs::remove(temporary);}
#endif
    committed=true;
}
void publishText(const std::filesystem::path& path,const std::string& data,bool replace){
    Destination dest(path,replace);textWrite(dest.path(),data);dest.commit();
}
}
