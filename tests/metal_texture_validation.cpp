#include "src/native_metal/renderer/MCLAMetalTextureValidation.h"
#include <cassert>
#include <iostream>
using namespace mcla::metal;
int main(){
 for(unsigned n:{1,7,8,9,64,1024})for(unsigned count:{1,8,64,128}){
  unsigned hits=0;for(unsigned b=0;b<n;++b)hits+=SampleTextureBlock(b,n,count);
  assert(hits==std::min(n,count));assert(SampleTextureBlock(0,n,count));
  if(count>1)assert(SampleTextureBlock(n-1,n,count));
  assert(!SampleTextureBlock(n,n,count));
 }
 for(unsigned n=1;n<1200;++n)for(unsigned count:{1,8,16,64,128})
  for(unsigned b=0;b<n;++b){
   bool expected=n<=count;
   if(count==1)expected=b==0;
   else if(!expected)for(unsigned i=0;i<count;++i)expected|=b==uint64_t(n-1)*i/(count-1);
   assert(SampleTextureBlock(b,n,count)==expected);
  }
 assert(SampleTextureBlock(UINT64_MAX-1,UINT64_MAX,128));
 assert(!SampleTextureBlock(0,0));assert(!SampleTextureBlock(0,5,0));
 uint8_t memory[16]={};TextureBlockSample sample;sample.address=0;sample.size=16;
 auto read=[&](uint32_t a,uint32_t){return memory+a;};
 assert(TextureSamplesMatch(std::span(&sample,1),read));memory[11]=1;
 assert(!TextureSamplesMatch(std::span(&sample,1),read));
 std::cout<<"Texture validation sample coverage and changed-byte detection passed\n";
}
