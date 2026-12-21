#pragma once
#include <filesystem>
#include <string>
namespace astra {
// Publish only after encoding succeeds. Never stream directly over a prior export.
class Destination {
    std::filesystem::path target,temporary;
    bool replace=false,committed=false;
public:
    Destination(const std::filesystem::path& file,bool overwrite);
    ~Destination();
    Destination(const Destination&)=delete;
    const std::filesystem::path& path()const{return temporary;}
    void commit();
};
void publishText(const std::filesystem::path&,const std::string&,bool overwrite);
}
