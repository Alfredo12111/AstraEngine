#pragma once
#include "apps/app.hpp"
#include "engine/core/performance.hpp"
#include "engine/platform/output.hpp"
#include <json.hpp>
#include <iostream>
namespace astra {
// Track actual presentation intervals. First frame and steady-state timing are separate.
struct PresentationLog {
    using J=nlohmann::json;
    std::vector<double> spacing,rendering,display;
    Clock::time_point previous{};
    double first=0;
    bool enabled=false;
    int warmup=8;
    void add(int i,double r,double p,Clock::time_point start,Clock::time_point current){
        if(!enabled)return;
        if(!i)first=ms(start);
        if(i>=warmup&&previous!=Clock::time_point{}&&spacing.size()<100000){
            spacing.push_back(std::chrono::duration<double,std::milli>(current-previous).count());
            rendering.push_back(r);display.push_back(p);
        }
        previous=current;
    }
    static J stats(const std::vector<double>& data){
        auto t=summarize(data);
        return {{"mean",t.average},{"median",t.median},{"p95",t.p95},{"max",t.maximum}};
    }
    void write(const Options& opts,int count,double elapsed,J json){
        if(!enabled)return;
        auto interval=stats(spacing);
        double mean=interval["mean"];
        json.update(J{{"format","astra.presentation"},{"version",1},{"frames",count},{"elapsedMs",elapsed},
            {"warmup",std::min(count,warmup)},{"samples",spacing.size()},{"firstPresentationMs",first},
            {"renderMs",stats(rendering)},{"presentMs",stats(display)},{"intervalMs",interval},
            {"presentFPS",mean>0?1000/mean:0}});
        publishText(opts.report,json.dump(2)+"\n",opts.overwrite);
    }
};
}
