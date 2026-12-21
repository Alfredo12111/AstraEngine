#pragma once
#ifdef _WIN32
#include "ffmpeg.hpp"

namespace astra {
// Loaded on demand. Windows editions without Media Foundation still run
// the entire engine and can use FFmpeg for video.
class WindowsMovie {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    WindowsMovie(const std::filesystem::path&,const Encoding&);
    WindowsMovie(const WindowsMovie&)=delete;
    ~WindowsMovie();
    void write(std::span<const unsigned char>);
    void finish();
};
}
#endif
