#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <thread>
#include <vector>
#include <cstdio>
#include <algorithm>
int main(int argc,char**argv) { @autoreleasepool {
 if(argc!=2)return 2;
 auto device=MTLCreateSystemDefaultDevice();if(!device)return 3;
 std::vector<std::filesystem::path> paths;
 for(const auto&entry:std::filesystem::directory_iterator(argv[1]))
  if(entry.path().extension()==".metal")paths.push_back(entry.path());
 std::sort(paths.begin(),paths.end());
 std::atomic<size_t> index{0},failed{0},done{0};std::vector<std::thread> workers;
 for(int worker=0;worker<4;++worker)workers.emplace_back([&]{ @autoreleasepool {
  for(size_t i;(i=index.fetch_add(1))<paths.size();) { @autoreleasepool {
   auto path=paths[i];NSError*error=nil;
   NSString*source=[NSString stringWithContentsOfFile:[NSString stringWithUTF8String:path.c_str()] encoding:NSUTF8StringEncoding error:&error];
   auto options=[MTLCompileOptions new];options.languageVersion=MTLLanguageVersion3_1;
   options.preprocessorMacros=path.filename().string().starts_with("ps-")?
      @{@"__air__":@1,@"GTA4_RECOMP":@1,@"XENOS_RECOMP_PIXEL_SHADER":@1}:@{@"__air__":@1,@"GTA4_RECOMP":@1};
   auto library=source?[device newLibraryWithSource:source options:options error:&error]:nil;
   bool ok=library && library.functionNames.count;
   if(!ok)failed.fetch_add(1);
   std::ofstream log(path.string()+".validation.log");
   log<<(ok?"PASS\n":"FAIL\n")<<(error?error.localizedDescription.UTF8String:"")<<'\n';
   const auto complete=done.fetch_add(1)+1;
   if(complete%25==0) { printf("Metal compilation: %zu/%zu, failures %zu\n",complete,paths.size(),failed.load());fflush(stdout); }
  }}
 }});
 for(auto& worker:workers)worker.join();
 printf("Metal runtime compiler: %zu programs, %zu failures, device=%s\n",paths.size(),failed.load(),device.name.UTF8String);
 return failed?1:0;
}}
