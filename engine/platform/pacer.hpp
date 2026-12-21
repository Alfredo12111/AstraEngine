#pragma once
#include "engine/render/render.hpp"
namespace astra {
// Carry sub-millisecond scheduling error between frames. Rebase after a
// long pause so a missed deadline never causes a burst of stale frames.
class Pacer {
    Clock::time_point next{};
    Clock::duration period{};
    void* timer=nullptr;
public:
    Pacer();
    ~Pacer();
    Pacer(const Pacer&)=delete;
    Clock::time_point schedule(Clock::time_point start,double seconds);
    // false requests a portable event wait from the calling frontend.
    bool wait(double seconds,bool events);
};
}
