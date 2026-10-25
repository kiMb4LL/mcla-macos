#include "src/native_metal/renderer/MCLAMetalDisplayModes.h"
#include <cassert>
#include <set>
#include <iostream>
using namespace mcla::metal;
int main(){
 for(auto display:{DisplaySize{1280,800},{1920,1080},{3456,2168},{3840,2160},{3440,1440},{3840,1600},{5120,1440},{7680,2160}})
  for(unsigned a=0;a<6;++a){
   auto m=DisplayResolutionChoices(display,a); assert(!m.empty()); std::set<unsigned> heights;
   for(size_t i=0;i<m.size();++i){assert(m[i].width>0 && m[i].height>0);assert(m[i].width<=display.width && m[i].height<=display.height);if(i)assert(heights.insert(m[i].height).second);}
   auto fit=m[0];assert(fit.width==display.width || fit.height==display.height);
   if(a==4)assert(std::abs(double(fit.width)/fit.height-32./9)<.01);
   if(a==1)assert(std::abs(double(fit.width)/fit.height-16./9)<.01);
  }
 auto wide=DisplayResolutionChoices({5120,1440},4);bool found=false;for(auto m:wide)found|=m.width==3840&&m.height==1080;assert(found);
 assert(FitDisplayAspect({3440,1440},3).width==3440);
 std::cout<<"48 display/aspect combinations: bounds, unique choices, fit and ultrawide passed\n";
}
