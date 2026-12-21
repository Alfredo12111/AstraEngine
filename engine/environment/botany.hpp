#pragma once
#include "engine/geometry/builder.hpp"
namespace astra::botany {
enum class Species { Spruce, Pine, Birch, Willow };
struct Bark {
    U dark,light,twig,needles,tips,ice,snow;
};
struct Crown {
    U fine,middle,far;
    U plant(Scene&,U group,M local,float tint=1)const;
};
// Trees share a 16 metre design height, shrubs 2.6 metres. The topology
// (including forks) is seeded separately from the density of a stand.
Crown grow(Scene&,Species,const Bark&,U seed,int detail);
U meadow(Scene&,const Bark&,U seed);
}
