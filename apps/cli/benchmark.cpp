#include "benchmark.hpp"
#include "engine/platform/output.hpp"
#include "engine/core/performance.hpp"
#include "engine/scene/hydrology_format.hpp"
#include <iostream>
#include <iomanip>
#include <numeric>
namespace astra {
using namespace format;
namespace {
J distribution(Timing t){return {{"mean",t.average},{"median",t.median},{"p95",t.p95},{"max",t.maximum}};}
}
int benchmark(Options& o,Session& session,const Atlas& atlas,double generationMs,double startupMs){
    const Scene& s=session.data;
    auto& device=*session.renderer;
    int n=o.frames?o.frames:120;
    auto& path=s.path(o.preset);
    int w=o.cols?o.cols:o.width/o.glyphW,h=o.rows?o.rows:o.height/o.glyphH;
    Navigation nav(s,o);Governor control;
    auto view=[&]{return View(nav.camera,w,h,o.aspect);};
    auto firstTick=Clock::now();Output result=session.frame(view(),atlas,o.settings,nav.time,nav.phase(s,o),o.diagnostics);
    double first=ms(firstTick);
    result.grid.verify();
    for(int j=0;j<7&&!interrupted;++j){
        nav.update(s,o,1./o.fps);result=session.frame(view(),atlas,o.settings,nav.time,nav.phase(s,o));
    }
    std::vector<double> intervals,latency,deviceTime,pose,prep,as,trace,history,map,readback;
    U maxQueue=0;Size reused=0;
    std::uint64_t rays=0,primary=0,hits=0,secondary=0;
    std::array<U,6> rates{};
    int previousTier=-1,tierChanges=0;
    // Diagnose displayed temporal changes separately from sample reuse.
    // Integrate measured foreground coverage instead of numeric codepoint
    // distance, which has no relationship to perceived brightness.
    std::array<float,128> ink{};
    for(auto& g:atlas.glyphs)ink[U(g.base.xyz.x)]=g.base.xyz.y;
    Grid previous;
    if(o.diagnostics)previous=result.grid;
    std::uint64_t flips=0,pops=0,lit=0;
    double delta=0;
    int submitted=0,completed=0;
    // Sparse checkpoints for long runs. Sample after a completed frame,
    // including the process overhead in elapsed wall time.
    J checkpoints=J::array();
    std::uint64_t lastRays=0;
    int lastCompleted=0;
    double checkpointMs=0;
    auto start=Clock::now(),tick=start;
    while(completed<n&&!interrupted){
        while(submitted<n&&device.pending()<device.slots()){
            nav.update(s,o,1./o.fps);
            Settings settings=control.effective(o.settings,o.minSamples,s.usesOptics());
            if(previousTier>=0&&previousTier!=control.tier())++tierChanges;
            previousTier=control.tier();
            session.submit(view(),atlas,settings,nav.time,nav.phase(s,o),o.diagnostics);
            pose.push_back(session.poseMs);++submitted;++rates[control.tier()];
        }
        result=device.take();
        auto& r=result.stats;
        if(o.diagnostics){
            for(auto& f:result.features)reused+=f.motion.w>1.001f;
            for(Size i=0;i<result.grid.cells.size();++i){
                auto a=result.grid.cells[i],b=previous.cells[i];
                if(code(a)==' '&&code(b)==' ')continue;
                auto brightness=[&](Cell c){return luma(rgb(c))*ink[U(code(c))];};
                float difference=std::abs(brightness(a)-brightness(b));
                delta+=difference;pops+=difference>.18f;flips+=code(a)!=code(b);++lit;
            }
            previous=result.grid;
        }
        result.grid.verify();++completed;
        maxQueue=std::max(maxQueue,r.queued);
        primary+=r.primary;rays+=r.rays;hits+=r.hits;secondary+=r.secondary;
        prep.push_back(r.prepareMs);latency.push_back(r.latencyMs);
        as.push_back(r.asMs);trace.push_back(r.lightingMs);history.push_back(r.historyMs);
        map.push_back(r.mappingMs);readback.push_back(r.readbackMs);deviceTime.push_back(r.deviceMs());
        intervals.push_back(ms(tick));tick=Clock::now();
        if(n>=1800&&!o.report.empty()&&(completed==n||completed%((n+59)/60)==0)){
            double elapsed=ms(start);
            int block=completed-lastCompleted;
            auto resident=resources();
            checkpoints.push_back({{"frames",completed},{"elapsedMs",elapsed},
                {"simulatedSeconds",o.time+(o.paused?0.:(completed+7.)/o.fps)},
                {"blockFPS",1000.*block/std::max(.001,elapsed-checkpointMs)},{"raysPerFrame",(rays-lastRays)/block},
                {"workingSet",resident.working},{"peakWorkingSet",resident.peak},{"allocator",r.gpuBytes},
                {"representedTriangles",r.triangles},{"lastTier",control.tier()}});
            lastRays=rays;lastCompleted=completed;checkpointMs=elapsed;
        }
        if(o.adaptive&&control.update(r.deviceMs()+r.prepareMs+session.poseMs,o.targetMs>0?o.targetMs:900./o.fps))session.cut=true;
    }
    if(interrupted)return 130;
    double elapsed=ms(start),fps=1000*n/elapsed;
    auto& r=result.stats;auto memory=resources();auto timing=summarize(intervals);
    auto mean=[](const std::vector<double>& v){return std::accumulate(v.begin(),v.end(),0.)/v.size();};
    std::cerr<<std::fixed<<std::setprecision(3)<<"First "<<first<<" ms | "<<n<<" measured frames after 8 warmup frames | "
        <<fps<<" rendered fps | mean "<<timing.average<<" median "<<timing.median<<" p95 "<<timing.p95<<" ms\n"
        <<"Pose "<<mean(pose)<<" prepare "<<mean(prep)<<" AS "<<mean(as)<<" trace "<<mean(trace)
        <<" history "<<mean(history)<<" map "<<mean(map)<<" copy "<<mean(readback)<<" ms | backlog "<<maxQueue<<"\n"
        <<rays/n<<" rays/frame, "<<primary/n<<" primary, "<<secondary/n<<" secondary, "<<100.*hits/std::max<std::uint64_t>(primary,1)<<"% hit | "
        <<r.triangles<<" represented triangles | "<<(r.gpuBytes>>20)<<" MiB device allocations, "<<(memory.working>>20)<<" MiB process\n";
    auto conditional=[&](double x){return x/std::max<std::uint64_t>(1,lit);};
    if(o.diagnostics)std::cerr<<"Active-cell glyph change "<<100*conditional(double(flips))<<"%, ink delta "<<conditional(delta)
        <<", large changes "<<100*conditional(double(pops))<<"%, history reuse "<<100.*reused/(double(n)*w*h)<<"%\n";
    if(!o.report.empty()){
        J timings=J::object();
        auto add=[&](const char* key,auto& v){timings[key]=distribution(summarize(v));};
        add("completion",intervals);add("latency",latency);add("device",deviceTime);
        add("pose",pose);add("submission",prep);add("acceleration",as);add("lighting",trace);
        add("history",history);add("glyphs",map);add("readback",readback);
        J doc={{"format","astra.benchmark"},{"version",1},{"device",device.name()},{"driver",r.driver},{"cpu",memory.cpu},
            {"scene",s.name},{"preset",path.id},{"configuration",parse(renderSettings(o),"render").at("render")},
            {"columns",w},{"rows",h},{"paused",o.paused},{"skipPipelineCache",o.cold},{"threadsRequested",o.threads},
            {"generator",{{"sectors",o.generator.sectors},{"rings",o.generator.rings},{"lattice",o.generator.lattice},
                {"detail",o.generator.detail},{"speed",o.generator.speed},{"scale",o.generator.scale},{"lights",o.generator.lights},{"seed",o.generator.seed}}},{"diagnosticReadback",o.diagnostics},
            {"warmup",8},{"frames",n},{"generationMs",generationMs},{"backendStartupMs",startupMs},
            {"firstFrameMs",first},{"measurementMs",elapsed},{"renderFPS",fps},{"maxPending",maxQueue},{"tierFrames",rates},{"tierChanges",tierChanges},
            {"passesMs",timings},{"pipelineMs",r.shaderMs},{"cacheBytes",r.cachedBytes},
            {"memoryBytes",{{"hostTotal",memory.ram},{"hostAvailable",memory.available},{"workingSet",memory.working},{"peakWorkingSet",memory.peak},
                {"gpuTotal",r.gpuTotal},{"gpuAllowance",r.gpuBudget},{"allocator",r.gpuBytes},{"geometry",r.geometryBytes},
                {"acceleration",r.accelBytes},{"blasRaw",r.blasRawBytes},{"blasPacked",r.blasBytes}}},
            {"lastFrame",{{"uniqueTriangles",s.triangleCount()},{"representedTriangles",r.triangles},{"meshes",s.meshes.size()},
                {"instances",r.instances},{"residentInstances",r.resident},{"entered",r.entered},{"evicted",r.evicted},{"lodTiers",r.levels}}},
            {"work",{{"totalRays",rays},{"primary",primary},{"primaryHits",hits},{"secondaryBounces",secondary},
                {"meanSecondaryPerCameraRay",double(secondary)/std::max<std::uint64_t>(1,primary)},{"visibility",rays-secondary-primary},
                {"historyReuseFraction",o.diagnostics?J(double(reused)/(double(n)*w*h)):J(nullptr)}}}};
        if(!checkpoints.empty())doc["checkpoints"]=std::move(checkpoints);
        if(s.hydrology.enabled)doc["hydrology"]=hydrologyFields(s.hydrology);
        if(s.climate.enabled){
            auto& w0=s.climate;
            doc["generator"]["forest"]=o.generator.forest;
            doc["weather"]={{"fog",w0.fog},{"snow",w0.snow},{"wind",w0.wind},{"visibility",w0.visibility},
                {"tracking",w0.tracking},{"traffic",w0.traffic},{"beacons",w0.beacons},{"vegetation",w0.vegetation},
                {"interval",w0.interval},{"cloudBase",w0.cloudBase},{"daylight",w0.daylight},{"steps",w0.steps}};
        }
        if(o.diagnostics)doc["temporal"]={{"activeCellPairs",lit},{"changedGlyphFraction",conditional(double(flips))},
            {"meanAbsoluteInkChange",conditional(delta)},{"over18PercentInkChange",conditional(double(pops))}};
        publishText(o.report,doc.dump(2)+"\n",o.overwrite);
    }
    if(!o.output.empty())save(result.grid,atlas,o,o.output);
    return 0;
}
}
