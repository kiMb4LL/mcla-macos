#include "src/native_metal/renderer/MCLAPaintClearcoat.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
int main(int argc,char**argv) {
  using namespace mcla::metal;
  assert(PaintClearcoatWord(kPaintProbeShader,3456,2168)==3072);
  assert(PaintClearcoatWord(kPaintProbeShader+1,3456,2168)==0);
  assert(PaintClearcoatWord(kPaintProbeShader,512,256)==0);
  assert(PaintClearcoatWord(kPaintProbeShader,512,512)==0);
  std::string bad="unrelated shader";
  assert(!InstrumentPaintClearcoat(bad) && bad=="unrelated shader");
  assert(argc==3);
  std::ifstream f(argv[1]);std::string s{std::istreambuf_iterator<char>(f),{}};
  auto changed=s;auto anchor=changed.find("\tr10.x = (float)((r1.w * r1.y + g_MCLAConstants(101).y));");
  assert(anchor!=std::string::npos);changed.replace(anchor,22,"unknown_material_value");
  auto before=changed;assert(!InstrumentPaintClearcoat(changed) && changed==before);
  assert(InstrumentPaintClearcoat(s));auto once=s;
  assert(InstrumentPaintClearcoat(s) && s==once);
  assert(s.find("mclaPaintMode")==std::string::npos);
  assert(s.find("mclaCoatSharp-mclaCoatSoft")!=std::string::npos);
  std::ofstream(argv[2])<<s;
  std::cout<<"PASS production clearcoat scope, reflection feedback exclusion, atomic refusal, idempotence\n";
}
