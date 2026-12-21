#pragma once
#include "app.hpp"
namespace astra {
struct ExportProgress {
    int total=0,submitted=0,encoded=0;
    double elapsed=0,renderMs=0;
};
class Export {
    struct Impl;
    std::unique_ptr<Impl> data;
public:
    Export(Options,Session&);
    ~Export();
    ExportProgress progress()const;
    // Advance by at most one frame. Return true once the file is published.
    bool tick();
    const Grid& preview()const;
    const Atlas& font()const;
};
// A requested still at the origin of a loop uses the same pre-roll as a movie.
Output loopStill(const Options&,Session&,const Atlas&,bool diagnostic);
int exportVideo(const Options&,Session&);
double phaseFor(const Path&,double normalized);
}
