#pragma once
#include <string>
#include <cstdint>
namespace mcla::metal {
inline constexpr uint64_t kPaintProbeShader=0x439B193A3F675533ull;
inline constexpr unsigned kPaintProbeShift=8;
// Only a diagnostic launch instruments this exact observed shader. Refuse
// changed instruction shapes rather than guessing where to capture a value.
inline bool InstrumentPaintProbe(std::string& source) {
  if(source.find("MCLA_PAINT_PROBE_V3")!=std::string::npos)return true;
  auto append=[&](const std::string& anchor,const std::string& extra){
    auto at=source.find(anchor);
    if(at==std::string::npos || source.find(anchor,at+anchor.size())!=std::string::npos)return false;
    source.insert(at+anchor.size(),extra);return true;
  };
  std::string candidate=source;
  bool ok=append("\tr9.xyz = (float3)((r1.yyy * r2.xyz));",
      "\n\tfloat3 mclaPaintNormal=r9.xyz; // MCLA_PAINT_PROBE_V3\nuint mclaPaintMode=(*reinterpret_cast<device uint*>(g_PushConstants.SharedConstants+1056)>>8)&15u;");
  ok=ok && append("\tr10.x = (float)((r1.w * r1.y + g_MCLAConstants(101).y));",
      "\n\tfloat mclaPaintFresnel=r10.x;");
  ok=ok && append("s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex, r1.yw, float2(0, 0), GetTextureLodBias(0)).xyz;",
      "\n\tfloat3 mclaPaintSharp=r10.xyz; float2 mclaPaintUV=r1.yw; if(mclaPaintMode==6u)r10.xyz=0.0f;");
  ok=ok && append("s1_Texture2DDescriptorIndex, s1_SamplerDescriptorIndex, r0.xy, float2(0, 0), GetTextureLodBias(1)).xyz;",
      "\n\tfloat3 mclaPaintSoft=r13.xyz; if(mclaPaintMode==7u)r13.xyz=0.0f;");
  ok=ok && append("\tps = g_MCLAConstants(105).w + r0.x;\n\tr0.x = ps;",
      "\n\tfloat mclaPaintSharpWeight=r0.x;");
  const std::string anchor="// MCLA_MINMAX_SOURCE_ALPHA_ABI=1";
  auto at=source.find(anchor);
  if(!ok || at==std::string::npos || source.find(anchor,at+anchor.size())!=std::string::npos){source=candidate;return false;}
  source.insert(at,R"(
if(mclaPaintMode==1u)output.oC0.rgb=mclaPaintSharp;
if(mclaPaintMode==2u)output.oC0.rgb=mclaPaintSoft;
if(mclaPaintMode==3u)output.oC0.rgb=float3(mclaPaintFresnel);
if(mclaPaintMode==4u)output.oC0.rgb=mclaPaintNormal*0.5f+0.5f;
if(mclaPaintMode==5u)output.oC0.rgb=float3(fract(mclaPaintUV),0.0f);
if(mclaPaintMode==8u)output.oC0.rgb=input.iColor1.xyz;
if(mclaPaintMode==9u)output.oC0.rgb=float3(mclaPaintSharpWeight);
if(mclaPaintMode==10u)output.oC0.rgb=input.iColor0.xyz;
// Experimental material comparison: restore only sharp detail above the
// filtered environment. Preserve base color, alpha and the existing lighting.
if(mclaPaintMode==11u || mclaPaintMode==12u) {
  float strength=mclaPaintMode==11u?0.5f:1.0f;
  output.oC0.rgb+=max(mclaPaintSharp-mclaPaintSoft,float3(0.0f))*
      clamp(mclaPaintFresnel,0.0f,1.0f)*strength;
}
)");
  return true;
}
inline uint32_t PaintProbeWord(uint64_t shader,unsigned mode,bool enabled,unsigned width,unsigned height){
  return enabled && width>512 && height>256 && shader==kPaintProbeShader && mode<=12 ? mode<<kPaintProbeShift:0;
}
}
