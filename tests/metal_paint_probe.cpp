#include "src/native_metal/renderer/MCLAPaintProbe.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
int main(int argc,char**argv){
 using namespace mcla::metal;
 assert(PaintProbeWord(kPaintProbeShader,5,true,3456,2168)==1280);
 assert(PaintProbeWord(kPaintProbeShader+1,1,true,3456,2168)==0);
 assert(PaintProbeWord(kPaintProbeShader,1,false,3456,2168)==0);
 assert(PaintProbeWord(kPaintProbeShader,13,true,3456,2168)==0);
 assert(PaintProbeWord(kPaintProbeShader,1,true,512,256)==0);
 assert(PaintProbeWord(kPaintProbeShader,10,true,3456,2168)==2560);
 assert(PaintProbeWord(kPaintProbeShader,12,true,3456,2168)==3072);
 std::string bad="unrelated shader";assert(!InstrumentPaintProbe(bad)&&bad=="unrelated shader");
 assert(argc==3);std::ifstream f(argv[1]);std::string s{std::istreambuf_iterator<char>(f),{}};
 assert(InstrumentPaintProbe(s));auto once=s;assert(InstrumentPaintProbe(s)&&s==once);
 std::ofstream(argv[2])<<s;
 std::cout<<"PASS launch/material gating, changed-shape refusal, idempotence and actual paint instrumentation\n";
}
