#include "performance.hpp"
#include <numeric>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#include <intrin.h>
#else
#include <unistd.h>
#include <sys/resource.h>
#endif
namespace astra {
Resources resources(){
    Resources r;
#ifdef _WIN32
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
    if(GlobalMemoryStatusEx(&memory)){r.ram=memory.ullTotalPhys;r.available=memory.ullAvailPhys;}
    PROCESS_MEMORY_COUNTERS process{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&process,sizeof(process))){
        r.working=process.WorkingSetSize;r.peak=process.PeakWorkingSetSize;
    }
#if defined(_M_X64) || defined(_M_IX86)
    int words[13]{};
    for(unsigned i=0;i<3;++i)__cpuid(words+i*4,int(0x80000002+i));
    r.cpu=std::string(reinterpret_cast<char*>(words));
#else
    r.cpu="Windows ARM";
#endif
#else
    auto page=sysconf(_SC_PAGESIZE);
    r.ram=std::uint64_t(sysconf(_SC_PHYS_PAGES))*page;
    r.available=std::uint64_t(sysconf(_SC_AVPHYS_PAGES))*page;
    struct rusage usage{};getrusage(RUSAGE_SELF,&usage);r.peak=std::uint64_t(usage.ru_maxrss)*1024;
    // Include reclaimable file cache on Linux rather than relying on free pages.
    std::ifstream mem("/proc/meminfo");std::string field,units;std::uint64_t kib=0;
    while(mem>>field>>kib>>units)if(field=="MemAvailable:"){r.available=kib*1024;break;}
    std::ifstream in("/proc/self/statm");std::uint64_t unused=0,working=0;in>>unused>>working;r.working=working*page;
    std::ifstream cpu("/proc/cpuinfo");std::string line;
    while(std::getline(cpu,line))if(line.starts_with("model name")){r.cpu=line.substr(line.find(':')+2);break;}
#endif
    return r;
}
void requireHostMemory(std::uint64_t extra,const char* stage){
    // Large transient allocations and repeated asset imports can overlap
    // the previous editor scene. Leave space for the OS and presentation.
    if(extra<(32ull<<20))return;
    auto r=resources();
    if(r.available&&extra>r.available*3/4)
        throw std::runtime_error(std::string("Low free host memory at ")+stage+" (need about "+
            std::to_string((extra+(1<<20)-1)>>20)+" MiB plus headroom). Reduce scene detail or cell count.");
}
Timing summarize(std::vector<double> values){
    if(values.empty())return {};
    std::sort(values.begin(),values.end());
    auto percentile=[&](double fraction){
        double x=fraction*(values.size()-1);Size i=Size(x);
        double a=values[i],b=values[std::min(i+1,values.size()-1)];
        return a+(b-a)*(x-i);
    };
    return {std::accumulate(values.begin(),values.end(),0.)/values.size(),percentile(.50),percentile(.95),values.back()};
}
// Keep distinct positions inside each character when tracing glass. Dropping
// both the spatial probes and paths at once costs most of a fine glyph's edge
// information. At 12 probes x 3 paths the first steps are 12 x 2 and 12 x 1.
static Settings budget(const Settings& base,int minimum,int level,bool optical){
    auto s=base;
    if(level>=1)s.bounces=std::min(2,s.bounces);
    if(level>=2){s.ao=0;s.lod=std::max(.1f,s.lod*.85f);}
    if(level>=3){s.bounces=1;s.localLights=std::min(1,s.localLights);}
    if(level>=4)s.lod=std::max(.1f,s.lod*.75f);
    if(optical){
        for(int i=0;i<level;++i){
            if(s.spp>1)s.spp=i<2?(s.spp+1)/2:1;
            else s.samples=s.samples==6?4:std::max(1,s.samples/2);
        }
    }else{
        if(level>=1){
            s.spp=std::max(1,s.spp/2);
            if(s.samples>=6)s.samples=s.samples==12?6:4;
        }
        if(level>=2){s.samples=std::min(4,s.samples);s.spp=1;}
        if(level>=3)s.samples=std::min(2,s.samples);
        if(level>=4)s.samples=1;
    }
    s.samples=std::clamp(s.samples,std::min(minimum,base.samples),base.samples);
    if(level>=4&&(!optical||s.samples<4))s.ascii.mapping=Mapping::Edges;
    return s;
}
Settings Governor::effective(const Settings& base,int minimum,bool optical){
    auto current=budget(base,minimum,level,optical);
    recovery=.62;
    if(optical&&level){
        // A fast frame at a lower tier is insufficient evidence to promote:
        // predict the additional primary paths before invalidating history.
        auto higher=budget(base,minimum,level-1,true);
        recovery=std::min(.72,.92*current.samples*current.spp/(higher.samples*higher.spp));
    }
    return current;
}
bool Governor::update(double cost,double target){
    if(!(cost>=0&&target>0))return false;
    mean=mean?mean*.82+cost*.18:cost;
    if(hold){--hold;return false;}
    over=mean>target*1.09?over+1:0;under=mean<target*recovery?under+1:0;
    int wanted=std::clamp(level+(over>=5?1:under>=66?-1:0),0,5);
    if(wanted==level)return false;
    level=wanted;over=under=0;hold=24;return true;
}
}
