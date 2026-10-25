// GPU integration test for the portable three-pass SMAA path.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "src/native_metal/renderer/MCLAMetalHelpers.h"
#include "src/native_metal/renderer/postfx/smaa/MCLASmaaSources.h"
#include "src/native_metal/renderer/postfx/smaa/AreaTex.h"
#include "src/native_metal/renderer/postfx/smaa/SearchTex.h"
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <stdexcept>
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){@autoreleasepool {try {
 auto device=MTLCreateSystemDefaultDevice();check(device!=nil,"Metal device");
 auto queue=[device newCommandQueue];NSError* error=nil;
 auto options=[MTLCompileOptions new];options.languageVersion=MTLLanguageVersion3_1;
 auto helper=[device newLibraryWithSource:kMCLAMetalHelpers options:options error:&error];check(helper!=nil,"helper library");
 const MTLPixelFormat formats[]={MTLPixelFormatRG8Unorm,MTLPixelFormatRGBA8Unorm,MTLPixelFormatRGBA16Float};
 std::array<id<MTLRenderPipelineState>,3> pipelines;
 for(unsigned p=0;p<3;++p){
  auto lib=[device newLibraryWithSource:kMCLASmaaSources[p] options:options error:&error];check(lib!=nil,"SMAA library");
  auto d=[MTLRenderPipelineDescriptor new];d.vertexFunction=[helper newFunctionWithName:@"copyVertex"];
  d.fragmentFunction=[lib newFunctionWithName:p==0?@"mclaSmaaEdge":p==1?@"mclaSmaaWeight":@"mclaSmaaNeighborhood"];
  d.colorAttachments[0].pixelFormat=formats[p];pipelines[p]=[device newRenderPipelineStateWithDescriptor:d error:&error];
  if(!pipelines[p])fprintf(stderr,"%s\n",error.localizedDescription.UTF8String);
  check(pipelines[p]!=nil,"SMAA pipeline linkage");
 }
 auto make=[&](MTLPixelFormat format,unsigned w,unsigned h){
  auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
  d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead|MTLTextureUsageRenderTarget;
  return [device newTextureWithDescriptor:d];
 };
 auto area=make(MTLPixelFormatRG8Unorm,AREATEX_WIDTH,AREATEX_HEIGHT);
 [area replaceRegion:MTLRegionMake2D(0,0,AREATEX_WIDTH,AREATEX_HEIGHT) mipmapLevel:0 withBytes:areaTexBytes bytesPerRow:AREATEX_PITCH];
 auto search=make(MTLPixelFormatR8Unorm,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT);
 [search replaceRegion:MTLRegionMake2D(0,0,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT) mipmapLevel:0 withBytes:searchTexBytes bytesPerRow:SEARCHTEX_PITCH];
 auto sd=[MTLSamplerDescriptor new];sd.sAddressMode=sd.tAddressMode=MTLSamplerAddressModeClampToEdge;
 sd.minFilter=sd.magFilter=MTLSamplerMinMagFilterLinear;auto linear=[device newSamplerStateWithDescriptor:sd];
 sd.minFilter=sd.magFilter=MTLSamplerMinMagFilterNearest;auto point=[device newSamplerStateWithDescriptor:sd];
 for(auto shape:{std::array<unsigned,2>{96,64},{64,96}})for(bool diagonal:{false,true}) {
  auto w=shape[0],h=shape[1];std::vector<uint8_t> input(w*h*4);
  for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){auto i=(y*w+x)*4;auto v=x>12+y/3?255:0;
   input[i]=diagonal?v:51;input[i+1]=diagonal?v:102;input[i+2]=diagonal?v:153;input[i+3]=204;
  }
  auto source=make(MTLPixelFormatRGBA8Unorm,w,h);[source replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:input.data() bytesPerRow:w*4];
  std::array<id<MTLTexture>,3> t;for(unsigned p=0;p<3;++p)t[p]=make(formats[p],w,h);
  auto command=[queue commandBuffer];float metrics[]={1.f/w,1.f/h,float(w),float(h)};
  for(unsigned p=0;p<3;++p){
   auto rp=[MTLRenderPassDescriptor renderPassDescriptor];rp.colorAttachments[0].texture=t[p];rp.colorAttachments[0].loadAction=MTLLoadActionClear;rp.colorAttachments[0].storeAction=MTLStoreActionStore;
   auto e=[command renderCommandEncoderWithDescriptor:rp];[e setRenderPipelineState:pipelines[p]];[e setFragmentBytes:metrics length:sizeof(metrics) atIndex:0];
   if(p==0){[e setFragmentTexture:source atIndex:0];[e setFragmentSamplerState:point atIndex:0];}
   else if(p==1){[e setFragmentTexture:t[0] atIndex:0];[e setFragmentTexture:area atIndex:1];[e setFragmentTexture:search atIndex:2];[e setFragmentSamplerState:linear atIndex:0];[e setFragmentSamplerState:linear atIndex:1];[e setFragmentSamplerState:point atIndex:2];}
   else{[e setFragmentTexture:source atIndex:0];[e setFragmentTexture:t[1] atIndex:1];[e setFragmentSamplerState:linear atIndex:0];[e setFragmentSamplerState:linear atIndex:1];}
   [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[e endEncoding];
  }
  [command commit];[command waitUntilCompleted];check(command.status==MTLCommandBufferStatusCompleted,"GPU completion");
  std::vector<_Float16> output(w*h*4);[t[2] getBytes:output.data() bytesPerRow:w*8 fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
  unsigned blended=0;float worst=0;
  for(unsigned i=0;i<w*h;++i){float r=output[i*4];check(std::isfinite(r),"finite output");if(r>0.01f&&r<0.99f)++blended;
   if(!diagonal)for(unsigned c=0;c<4;++c)worst=std::max(worst,std::abs(float(output[i*4+c])-input[i*4+c]/255.f));
  }
  if(diagonal){check(blended>10,"diagonal receives AA");check(float(output[(w+1)*4])<.01f,"left corner orientation");check(float(output[(w*2-2)*4])>.99f,"right corner orientation");}
  else check(worst<.004f,"constant color/alpha preserved");
  printf("PASS %ux%u %s: blended pixels=%u max constant error=%g\n",w,h,diagonal?"diagonal":"constant",blended,worst);
 }
 return 0;
 }catch(const std::exception& e){fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}}
