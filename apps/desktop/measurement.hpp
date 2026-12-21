#pragma once
#include "editor.hpp"
#include "apps/measurement.hpp"
namespace astra {
struct DesktopLog : PresentationLog {
    J checkpoints=J::array();
    std::array<U,6> tierFrames{};
    int previousTier=-1,tierChanges=0;
    void checkpoint(int frame,double elapsed,double timeline,const Statistics& stats,int tier){
        // Sampling is opt-in and bounded even for an indefinite session.
        if(!enabled)return;
        ++tierFrames[tier];
        if(previousTier>=0&&previousTier!=tier)++tierChanges;
        previousTier=tier;
        if(checkpoints.size()>=2880||elapsed<30000.*checkpoints.size())return;
        auto rss=resources();
        checkpoints.push_back({{"frame",frame},{"elapsedMs",elapsed},{"simulationSeconds",timeline},
            {"rendererBytes",stats.gpuBytes},{"workingBytes",rss.working},{"peakWorkingBytes",rss.peak},
            {"tier",tier},{"activeInstances",stats.resident}});
    }
    void publish(const Options& opts,const Studio& live,int count,int w,int h,bool native,double elapsed){
        if(!enabled)return;
        auto& t=live.timing;
        const auto& cfg=live.options;
        write(opts,count,elapsed,{{"backend",t.device},{"swapchain",native?"Vulkan":"OpenGL"},
            {"hidden",opts.hidden},{"width",w},{"height",h},{"columns",t.columns},{"rows",t.rows},
            {"scene",live.world->name},{"preset",live.world->path(cfg.preset).id},{"quality",cfg.quality},{"cap",cfg.fps},{"lastTier",t.tier},
            {"tierFrames",tierFrames},{"tierChanges",tierChanges},{"checkpoints",checkpoints}});
        auto timing=summarize(spacing);
        if(timing.average>0)std::cerr<<"After warmup: "<<1000/timing.average<<" fps, p95 "<<timing.p95<<" ms\n";
    }
};
}
