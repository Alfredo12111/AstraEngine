#pragma once
#include "apps/app.hpp"
namespace astra {
int benchmark(Options&,Session&,const Atlas&,double generationMs,double startupMs);
}
