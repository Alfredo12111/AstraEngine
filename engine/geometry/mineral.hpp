#pragma once
#include "builder.hpp"

namespace astra::geo {
enum class Habit { Quartz, Blade, Spar, Splinter };
struct Mineral {
    Habit habit;
    U surface,fracture;
    U seed;
    // Unit-radius basal section, unit axial growth along Z. Scale and
    // orient the finished lattice with an instance transform.
    Mesh grow(std::string label,int detail)const;
};
}
