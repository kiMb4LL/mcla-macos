#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace mcla::metal {
struct DisplaySize { uint32_t width,height; };
inline constexpr std::array<const char*,6> kDisplayAspects={
    "auto","16:9","16:10","21:9","32:9","4:3"};
inline DisplaySize FitDisplayAspect(DisplaySize display,unsigned aspect) {
  if(!display.width || !display.height)return {1280,720};
  if(!aspect || aspect>=kDisplayAspects.size())return display;
  // Match actual ultrawide panel shapes in the marketing 21:9 family;
  // e.g. 3440x1440 and 2560x1080 are not exactly 21/9.
  if(aspect==3 && uint64_t(display.width)*10>=uint64_t(display.height)*22 &&
      uint64_t(display.width)*10<=uint64_t(display.height)*25)return display;
  constexpr DisplaySize ratios[]={{1,1},{16,9},{16,10},{43,18},{32,9},{4,3}};
  auto r=ratios[aspect];
  if(uint64_t(display.width)*r.height>uint64_t(display.height)*r.width)
    return {std::max(1u,uint32_t(uint64_t(display.height)*r.width/r.height)),display.height};
  return {display.width,std::max(1u,uint32_t(uint64_t(display.width)*r.height/r.width))};
}
inline std::vector<DisplaySize> DisplayResolutionChoices(DisplaySize display,unsigned aspect) {
  const auto fit=FitDisplayAspect(display,aspect);
  std::vector<DisplaySize> modes{fit}; // index zero means automatic/max fit.
  auto add=[&](DisplaySize m) {
    if(m.width<=display.width && m.height<=display.height &&
        (m.width!=fit.width || m.height!=fit.height))modes.push_back(m);
  };
  if(aspect==0 || aspect>=kDisplayAspects.size()) {
    for(uint32_t h:{480,720,900,1080,1200,1440,1600,1800,2160,2880,4320})
      if(h<fit.height)add({uint32_t((uint64_t(fit.width)*h+fit.height/2)/fit.height),h});
  } else {
    switch(aspect) {
    case 1:for(auto m:{DisplaySize{1280,720},{1600,900},{1920,1080},{2560,1440},
        {3200,1800},{3840,2160},{5120,2880},{7680,4320}})add(m);break;
    case 2:for(auto m:{DisplaySize{1280,800},{1440,900},{1680,1050},{1920,1200},
        {2560,1600},{2880,1800},{3840,2400},{5120,3200}})add(m);break;
    case 3:for(auto m:{DisplaySize{1280,540},{1920,810},{2560,1080},{3440,1440},
        {3840,1600},{5120,2160},{6880,2880}})add(m);break;
    case 4:for(auto m:{DisplaySize{1920,540},{2560,720},{3840,1080},
        {5120,1440},{7680,2160}})add(m);break;
    case 5:for(auto m:{DisplaySize{800,600},{1024,768},{1280,960},{1600,1200},
        {2048,1536},{2880,2160},{3840,2880}})add(m);break;
    }
  }
  return modes;
}
}
