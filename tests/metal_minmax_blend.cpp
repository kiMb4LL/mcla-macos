#include "src/native_metal/renderer/MCLAMinMaxBlend.h"
#include "src/native_metal/renderer/MCLAResourceBindingReuse.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace mcla::metal;
int main(){
 for(unsigned op=0;op<5;++op)for(unsigned src=0;src<17;++src)for(unsigned dst=0;dst<17;++dst){
  unsigned c=src|(op<<5)|(dst<<8);
  assert(MinMaxBlendFlags(c,false)==0);
  assert(MinMaxBlendFlags(c,true)==(((op==2||op==3)&&src==6&&dst==1)?1u:0u));
  unsigned a=(src<<16)|(op<<21)|(dst<<24);
  assert(MinMaxBlendFlags(a,true)==(((op==2||op==3)&&src==6&&dst==1)?2u:0u));
 }
 std::array<float,4> v{4,2,1,.25};auto out=ApplyMinMaxSourceFactor(v,3);
 assert(out[0]==1&&out[1]==.5&&out[2]==.25&&out[3]==.0625);
 assert(ApplyMinMaxSourceFactor(v,0)==v);
 v[3]=2;assert(ApplyMinMaxSourceFactor(v,3)==v);
 v[3]=0;out=ApplyMinMaxSourceFactor(v,3);for(float c:out)assert(c==0);
 std::array<uint8_t,kSharedConstantBytes> defaults{},destination;
 defaults[1056]=1;defaults[1068]=2;destination.fill(255);
 InitializeSharedConstants(destination.data(),defaults.data(),true);
 assert(destination[1056]==1&&destination[1068]==2&&destination[1071]==0);
 puts("PASS MIN/MAX state decoding, source-alpha oracle, disabled identity and extended constant reset");
}
