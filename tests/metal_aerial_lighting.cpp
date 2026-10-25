#include "src/native_metal/renderer/MCLAAerialLighting.h"
#include <cassert>
#include <initializer_list>
#include <limits>
#include <cstdio>
int main(){
 using mcla::metal::UseAerialLightingFallback;
 constexpr uint64_t city=0x15953A3E036B16DBull;
 assert(UseAerialLightingFallback(city,8999.f,-.999999f,true));
 assert(!UseAerialLightingFallback(city,8999.f,-.999999f,false));
 assert(!UseAerialLightingFallback(city+1,8999.f,-1,true));
 for(float h:{0.f,18.f,600.f,2048.f})assert(!UseAerialLightingFallback(city,h,-1,true));
 for(float d:{0.f,.5f,.95f})assert(!UseAerialLightingFallback(city,8999,d,true));
 assert(!UseAerialLightingFallback(city,std::numeric_limits<float>::infinity(),-1,true));
 assert(!UseAerialLightingFallback(city,8999,std::numeric_limits<float>::quiet_NaN(),true));
 puts("PASS aerial scope: observed city camera only; normal driving, other materials, disabled and invalid inputs excluded");
}
