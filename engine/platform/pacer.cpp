#include "pacer.hpp"
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif
namespace astra {
Pacer::Pacer(){
#if defined(_WIN32) && defined(CREATE_WAITABLE_TIMER_HIGH_RESOLUTION)
    // Private wait handle. No global resolution or power policy changes.
    timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_MODIFY_STATE|SYNCHRONIZE);
#endif
}
Pacer::~Pacer(){
#ifdef _WIN32
    if(timer)CloseHandle(timer);
#endif
}
Clock::time_point Pacer::schedule(Clock::time_point start,double seconds){
    auto d=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    if(period!=d||start-next>d/2||next-start>d/2)next=start;
    period=d;next+=d;
    return next;
}
bool Pacer::wait(double seconds,bool events){
    if(seconds<=0)return true;
#ifdef _WIN32
    if(timer){
        LARGE_INTEGER due;due.QuadPart=-std::max<LONGLONG>(1,LONGLONG(seconds*1.e7));
        if(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)){
            DWORD limit=DWORD(1000.*seconds)+25;
            if(!events)return WaitForSingleObject(timer,limit)!=WAIT_FAILED;
            DWORD result=MsgWaitForMultipleObjectsEx(1,&timer,limit,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            return result!=WAIT_FAILED;
        }
    }
#endif
    if(events)return false;
    std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
    return true;
}
}
