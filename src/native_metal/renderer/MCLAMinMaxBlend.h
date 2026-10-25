#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
namespace mcla::metal {
// Existing shader offsets remain unchanged. Four per-target flag words follow
// the 1056-byte shared block used by the original native adapter.
inline constexpr unsigned kMinMaxBlendFlagsOffset=1056;
inline constexpr unsigned kSharedConstantBytes=1072;
inline constexpr unsigned kColorMinMaxTimesAlpha=1,kAlphaMinMaxTimesAlpha=2;
constexpr uint32_t MinMaxBlendFlags(uint32_t control,bool enabled) {
  if(!enabled)return 0;
  const unsigned colorOp=(control>>5)&7,alphaOp=(control>>21)&7;
  const bool color=(colorOp==2||colorOp==3) && (control&31)==6 && ((control>>8)&31)==1;
  const bool alpha=(alphaOp==2||alphaOp==3) && ((control>>16)&31)==6 && ((control>>24)&31)==1;
  return (color?kColorMinMaxTimesAlpha:0)|(alpha?kAlphaMinMaxTimesAlpha:0);
}
inline std::array<float,4> ApplyMinMaxSourceFactor(std::array<float,4> color,uint32_t flags) {
  const float alpha=std::clamp(color[3],0.f,1.f);
  if(flags&kColorMinMaxTimesAlpha)for(unsigned i=0;i<3;++i)color[i]*=alpha;
  if(flags&kAlphaMinMaxTimesAlpha)color[3]*=alpha;
  return color;
}
}
