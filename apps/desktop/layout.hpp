#pragma once
#include <algorithm>
#include <cstdint>

namespace astra::layout {
// Screen coordinates may be negative or span displays of different heights.
// Keep coverage and recovery independent of any native windowing API.
struct Bounds {
    int x=0,y=0,w=0,h=0;
    bool operator==(const Bounds&)const=default;
    bool valid()const{return w>0&&h>0;}
};
inline float fraction(Bounds view,Bounds front){
    if(!view.valid()||!front.valid())return 0;
    auto length=[](std::int64_t a,int na,std::int64_t b,int nb){
        return std::max<std::int64_t>(0,std::min(a+na,b+nb)-std::max(a,b));
    };
    return float(double(length(view.x,view.w,front.x,front.w))*length(view.y,view.h,front.y,front.h)/
                 (double(view.w)*view.h));
}
inline float coverage(Bounds view,Bounds front,Bounds display){
    float area=fraction(view,front);
    return area>0&&fraction(display,front)>=1.f?1.f:area;
}
inline int frameLimit(int requested,float obscured){
    if(obscured>.995f)return 0;
    return obscured>.54f?std::min(5,requested):requested;
}
enum class Saving {None,Sleep,Hidden,Covered,Idle,Battery};
struct Budget {int fps;Saving reason=Saving::None;};
inline Budget wallpaperBudget(int fps,float obscured,bool sleep,bool idle,bool battery,bool strict,bool always){
    if(sleep)return {0,Saving::Sleep};
    if(always)return {fps};
    if(obscured>.995f||(strict&&obscured>.54f))return {0,Saving::Hidden};
    if(obscured>.54f)return {std::min(5,fps),Saving::Covered};
    if(idle)return {std::min(strict?2:6,fps),Saving::Idle};
    if(battery)return {std::min(strict?5:10,fps),Saving::Battery};
    return {fps};
}
// Only relocate a saved window which has lost its title bar. Respect user
// placements that span two displays on a functioning desktop.
inline bool reachable(Bounds window,Bounds work){
    return fraction({window.x,window.y,window.w,22},work)>.08f;
}
inline Bounds centered(Bounds window,Bounds work){
    if(!work.valid())return window;
    int width=std::min(window.w,std::max(240,work.w-32));
    int height=std::min(window.h,std::max(150,work.h-66));
    return {work.x+(work.w-width)/2,work.y+(work.h-height)/2,width,height};
}
}
