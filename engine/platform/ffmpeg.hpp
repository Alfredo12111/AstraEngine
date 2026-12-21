#pragma once
#include <filesystem>
#include <memory>
#include <span>
#include <string>
namespace astra {
struct Encoding {
    int width=1920,height=1080,fps=30,crf=13;
    std::string codec="h264";
    bool steady=false;
};
#ifdef _WIN32
bool ffmpegAvailable();
#endif
// An explicitly owned subprocess and binary stdin. No shell, no network,
// no concatenation of user-supplied codec names into executable arguments.
class Movie {
    struct Impl;
    std::unique_ptr<Impl> process;
public:
    Movie(const std::filesystem::path& file,const Encoding&);
    ~Movie();
    Movie(const Movie&)=delete;
    void write(std::span<const unsigned char> rgb);
    void finish();
    void cancel()noexcept;
};
}
