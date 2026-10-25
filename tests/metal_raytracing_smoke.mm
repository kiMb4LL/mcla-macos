// Ray-tracing capability and two-bounce reflection correctness test.
// Synthetic triangles only: this is not a game-reflection implementation.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <cstdio>
#include <stdexcept>
#include <cmath>
static void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){@autoreleasepool {try {
 auto device=MTLCreateSystemDefaultDevice();check(device!=nil,"Metal device");
 check(device.supportsRaytracing,"Ray tracing unsupported");
 struct Vertex {float x,y,z,pad;};
 Vertex vertices[]={{-2,-2,0,0},{2,-2,0,0},{0,2,0,0},{-2,-2,2,0},{2,-2,2,0},{0,2,2,0}};
 auto vertex=[device newBufferWithBytes:vertices length:sizeof(vertices) options:MTLResourceStorageModeShared];
 auto geometry=[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
 geometry.vertexBuffer=vertex;geometry.vertexStride=sizeof(Vertex);geometry.vertexFormat=MTLAttributeFormatFloat3;geometry.triangleCount=2;geometry.opaque=YES;
 auto descriptor=[MTLPrimitiveAccelerationStructureDescriptor descriptor];descriptor.geometryDescriptors=@[geometry];
 auto sizes=[device accelerationStructureSizesWithDescriptor:descriptor];
 auto scene=[device newAccelerationStructureWithSize:sizes.accelerationStructureSize];
 auto scratch=[device newBufferWithLength:sizes.buildScratchBufferSize options:MTLResourceStorageModePrivate];
 check(scene && scratch,"Acceleration-structure allocation");
 auto queue=[device newCommandQueue];auto build=[queue commandBuffer];auto encoder=[build accelerationStructureCommandEncoder];
 [encoder buildAccelerationStructure:scene descriptor:descriptor scratchBuffer:scratch scratchBufferOffset:0];[encoder endEncoding];
 [build commit];[build waitUntilCompleted];check(build.status==MTLCommandBufferStatusCompleted,"Acceleration-structure build");
 NSString* source=@R"MSL(
 #include <metal_stdlib>
 #include <metal_raytracing>
 using namespace metal;using namespace raytracing;
 kernel void reflectionProbe(primitive_acceleration_structure scene [[buffer(0)]],
                             device float4* results [[buffer(1)]],uint id [[thread_position_in_grid]]) {
   ray r;r.origin=float3((id&1)?10.f:0.f,0.f,1.f);r.direction=float3(0,0,-1);r.min_distance=0.001f;r.max_distance=100.f;
   intersector<triangle_data> trace;trace.assume_geometry_type(geometry_type::triangle);trace.force_opacity(forced_opacity::opaque);
   auto first=trace.intersect(r,scene);
   if(first.type==intersection_type::none){results[id]=float4(-1);return;}
   float3 hit=r.origin+first.distance*r.direction;
   r.direction=reflect(r.direction,float3(0,0,1));r.origin=hit+r.direction*0.001f;
   auto second=trace.intersect(r,scene);
   results[id]=float4(first.distance,float(first.primitive_id),second.type==intersection_type::none?-1.f:second.distance,float(second.primitive_id));
 }
 )MSL";
 NSError* error=nil;auto options=[MTLCompileOptions new];options.languageVersion=MTLLanguageVersion3_1;
 auto lib=[device newLibraryWithSource:source options:options error:&error];
 if(!lib)fprintf(stderr,"%s\n",error.localizedDescription.UTF8String);check(lib!=nil,"Ray kernel compilation");
 auto pipeline=[device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"reflectionProbe"] error:&error];check(pipeline!=nil,"Ray pipeline");
 constexpr unsigned count=4096;auto output=[device newBufferWithLength:count*4*sizeof(float) options:MTLResourceStorageModeShared];
 auto command=[queue commandBuffer];auto compute=[command computeCommandEncoder];[compute setComputePipelineState:pipeline];
 [compute setAccelerationStructure:scene atBufferIndex:0];[compute setBuffer:output offset:0 atIndex:1];
 [compute dispatchThreads:MTLSizeMake(count,1,1) threadsPerThreadgroup:MTLSizeMake(pipeline.threadExecutionWidth,1,1)];[compute endEncoding];
 [command commit];[command waitUntilCompleted];check(command.status==MTLCommandBufferStatusCompleted,"Ray dispatch completion");
 auto values=(const float*)output.contents;
 for(unsigned i=0;i<count;++i){auto p=values+4*i;if(i&1)check(p[0]==-1,"Expected ray miss");else check(std::abs(p[0]-1)<.001 && p[1]==0 && std::abs(p[2]-1.999)<.001 && p[3]==1,"Two-bounce reflected hit");}
 printf("PASS device=%s supportsRaytracing=1 rays=%u correct first/reflected hits and misses; GPU dispatch %.3f ms; AS bytes=%lu\n",device.name.UTF8String,count,(command.GPUEndTime-command.GPUStartTime)*1000,(unsigned long)sizes.accelerationStructureSize);
 return 0;
 }catch(const std::exception& error){fprintf(stderr,"FAIL %s\n",error.what());return 1;}
}}
