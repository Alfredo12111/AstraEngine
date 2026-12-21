#pragma once
#include "json_tools.hpp"
#include "engine/environment/hydrology.hpp"

namespace astra::format {
inline void readHydrology(const J& w,Hydrology& h){
    std::string at="/environment/hydrology";
    keys(w,at,{"sparkle","transparency","flow","ripples","falls","caustics","mist","visibility","particles","biology","steps","interfaces","reflect"});
    h.enabled=true;
    h.sparkle=num(w,"sparkle",h.sparkle,at,0,3);h.transparency=num(w,"transparency",h.transparency,at,0,3);
    h.flow=num(w,"flow",h.flow,at,0,3);h.ripples=num(w,"ripples",h.ripples,at,0,3);
    h.falls=num(w,"falls",h.falls,at,0,3);h.caustics=num(w,"caustics",h.caustics,at,0,3);
    h.mist=num(w,"mist",h.mist,at,0,3);h.visibility=num(w,"visibility",h.visibility,at,20,20000);
    h.particles=num(w,"particles",h.particles,at,0,3);h.biology=num(w,"biology",h.biology,at,0,3);
    h.steps=integer(w,"steps",h.steps,at,3,48);h.interfaces=integer(w,"interfaces",h.interfaces,at,1,12);
    h.reflect=boolean(w,"reflect",h.reflect,at);
}
inline J hydrologyFields(const Hydrology& h){
    return {
        {"sparkle",h.sparkle},{"transparency",h.transparency},{"flow",h.flow},{"ripples",h.ripples},
        {"falls",h.falls},{"caustics",h.caustics},{"mist",h.mist},{"visibility",h.visibility},
        {"particles",h.particles},{"biology",h.biology},{"steps",h.steps},{"interfaces",h.interfaces},{"reflect",h.reflect}};
}
}
