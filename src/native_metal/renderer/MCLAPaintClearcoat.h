#pragma once
#include "MCLAPaintProbe.h"

namespace mcla::metal {
// User-approved material enhancement, not a correction to Xbox shader math.
// Keep reflection-map renders unchanged to avoid feeding the enhancement back
// into the environment that the vehicle subsequently samples.
inline uint32_t PaintClearcoatWord(uint64_t shader,unsigned width,unsigned height) {
  return PaintProbeWord(shader,12,true,width,height);
}
inline bool InstrumentPaintClearcoat(std::string& source) {
  if(source.find("MCLA_PAINT_CLEARCOAT_V1")!=std::string::npos)return true;
  std::string candidate=source;
  auto append=[&](const std::string& anchor,const std::string& extra){
    auto at=candidate.find(anchor);
    if(at==std::string::npos || candidate.find(anchor,at+anchor.size())!=std::string::npos)return false;
    candidate.insert(at+anchor.size(),extra);return true;
  };
  bool ok=append("\tr10.x = (float)((r1.w * r1.y + g_MCLAConstants(101).y));",
      "\n\tfloat mclaCoatFresnel=r10.x; // MCLA_PAINT_CLEARCOAT_V1");
  ok=ok && append("s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex, r1.yw, float2(0, 0), GetTextureLodBias(0)).xyz;",
      "\n\tfloat3 mclaCoatSharp=r10.xyz;");
  ok=ok && append("s1_Texture2DDescriptorIndex, s1_SamplerDescriptorIndex, r0.xy, float2(0, 0), GetTextureLodBias(1)).xyz;",
      "\n\tfloat3 mclaCoatSoft=r13.xyz;");
  const std::string anchor="// MCLA_MINMAX_SOURCE_ALPHA_ABI=1";
  auto at=candidate.find(anchor);
  if(!ok || at==std::string::npos || candidate.find(anchor,at+anchor.size())!=std::string::npos)return false;
  candidate.insert(at,R"(
if(((*reinterpret_cast<device uint*>(g_PushConstants.SharedConstants+1056)>>8)&15u)==12u) {
  output.oC0.rgb+=max(mclaCoatSharp-mclaCoatSoft,float3(0.0f))*
      clamp(mclaCoatFresnel,0.0f,1.0f);
}
)");
  source=std::move(candidate);return true;
}
}
