#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "src/native_metal/renderer/MCLAMinMaxBlend.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
static void check(bool x,const char* message){if(!x)throw std::runtime_error(message);}
int main(){@autoreleasepool {try {
 auto d=MTLCreateSystemDefaultDevice();auto q=[d newCommandQueue];NSError* error=nil;
 NSString* shader=@R"M(
 #include <metal_stdlib>
 using namespace metal;
 vertex float4 v(uint id [[vertex_id]]) {float2 p=float2((id<<1)&2,id&2);return float4(p*2-1,0,1);}
 struct Params {float4 color;uint flags;};
 fragment float4 f(constant Params& p [[buffer(0)]]) {
 float4 c=p.color;float a=clamp(c.a,0.f,1.f);
 if(p.flags&1u)c.rgb*=a;if(p.flags&2u)c.a*=a;return c;
 })M";
 auto lib=[d newLibraryWithSource:shader options:nil error:&error];check(lib!=nil,"shader compilation");
 auto pd=[MTLRenderPipelineDescriptor new];pd.vertexFunction=[lib newFunctionWithName:@"v"];pd.fragmentFunction=[lib newFunctionWithName:@"f"];
 auto a=pd.colorAttachments[0];a.pixelFormat=MTLPixelFormatRGBA16Float;a.blendingEnabled=YES;
 a.rgbBlendOperation=MTLBlendOperationMax;a.alphaBlendOperation=MTLBlendOperationMax;
 a.sourceRGBBlendFactor=a.sourceAlphaBlendFactor=MTLBlendFactorSourceAlpha;
 a.destinationRGBBlendFactor=a.destinationAlphaBlendFactor=MTLBlendFactorOne;
 auto pipeline=[d newRenderPipelineStateWithDescriptor:pd error:&error];check(pipeline!=nil,"pipeline");
 auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:1 height:1 mipmapped:NO];td.storageMode=MTLStorageModeShared;td.usage=MTLTextureUsageRenderTarget;
 auto texture=[d newTextureWithDescriptor:td];
 for(float alpha:{0.f,.25f,.8f,1.f,2.f})for(unsigned flags:{0u,1u,2u,3u}){
  struct Params{float color[4];unsigned flags,pad[3];}p{{4,1,.25f,alpha},flags,{0,0,0}};
  auto cmd=[q commandBuffer];auto rp=[MTLRenderPassDescriptor renderPassDescriptor];rp.colorAttachments[0].texture=texture;rp.colorAttachments[0].loadAction=MTLLoadActionClear;rp.colorAttachments[0].storeAction=MTLStoreActionStore;rp.colorAttachments[0].clearColor=MTLClearColorMake(.1,.1,.1,.4);
  auto e=[cmd renderCommandEncoderWithDescriptor:rp];[e setRenderPipelineState:pipeline];[e setFragmentBytes:&p length:sizeof(p) atIndex:0];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[e endEncoding];[cmd commit];[cmd waitUntilCompleted];check(cmd.status==MTLCommandBufferStatusCompleted,"GPU completion");
  _Float16 result[4];[texture getBytes:result bytesPerRow:8 fromRegion:MTLRegionMake2D(0,0,1,1) mipmapLevel:0];
  auto expected=mcla::metal::ApplyMinMaxSourceFactor({4,1,.25f,alpha},flags);
  for(unsigned i=0;i<4;++i){float want=std::max(expected[i],i==3?.4f:.1f);check(std::abs(float(result[i])-want)<.004f,"GPU MIN/MAX result agrees with source-factor oracle");}
  if(alpha==.25f&&(flags==0||flags==3))printf("alpha=.25 flags=%u: GPU rgb=%g,%g,%g alpha=%g\n",flags,float(result[0]),float(result[1]),float(result[2]),float(result[3]));
 }
 puts("PASS Metal MAX ignores fixed-function factors; shader emulation matches expected source-alpha result");return 0;
 }catch(const std::exception& e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}
}}
