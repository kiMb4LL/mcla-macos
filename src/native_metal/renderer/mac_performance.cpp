// Opt-in native Metal telemetry. No GPU readback or additional GPU waits.
#include "MCLAGraphicsFoundation.h"
#include "mac_host.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
namespace {
using Clock=std::chrono::steady_clock;
struct Session {
  Clock::time_point start=Clock::now();
  std::mutex mutex;
  std::ofstream cpu,gpu,present,compile;
  double duration=180;
  std::atomic<bool> finished{false};
  Session() {
    if(const char* seconds=std::getenv("MCLA_METAL_BENCHMARK_SECONDS")) duration=std::clamp(std::atof(seconds),15.,3600.);
    if(const char* path=std::getenv("MCLA_METAL_BENCHMARK")) {
      std::filesystem::create_directories(path);
      std::ofstream(std::filesystem::path(path)/"metadata.json") << "{\"telemetry_format\":2,\"time_precision_digits\":17,\"readback\":false}\n";
      cpu.open(std::filesystem::path(path)/"cpu.csv");
      gpu.open(std::filesystem::path(path)/"gpu.csv");
      present.open(std::filesystem::path(path)/"present.csv");
      compile.open(std::filesystem::path(path)/"compilation.csv");
      for(auto* stream:{&cpu,&gpu,&present,&compile})*stream<<std::setprecision(17);
      cpu<<"frame,seconds,draws,failed_total,resolves,scene_width,scene_height,output_width,output_height,renderer_ms,native_draw_ms,present_ms,drawable_wait_ms,slot_wait_ms,pacing_ms,thread_wall_ms,thread_cpu_ms,upload_bytes,texture_checks,decoded_textures,cache_maintenance_ms,in_flight,gpu_errors\n";
      gpu<<"frame,seconds,gpu_ms,commit_to_gpu_ms,driver_ms\n";
      present<<"frame,seconds,drawable_presented_time\n";
      compile<<"seconds,kind,key,milliseconds\n";
    }
  }
  double Seconds() const { return std::chrono::duration<double>(Clock::now()-start).count(); }
  void Flush(){cpu.flush();gpu.flush();present.flush();compile.flush();}
};
bool Enabled() { static const bool enabled=std::getenv("MCLA_METAL_BENCHMARK")!=nullptr;return enabled; }
Session& Capture(){static Session session;return session;}
}
extern "C" {
bool MCLAGraphicsPerformanceCaptureActive() {
  if(!Enabled())return false;
  auto& s=Capture();
  if(s.finished.load(std::memory_order_relaxed)) return false;
  const bool active=s.Seconds()<s.duration;
  if(!active && !s.finished.exchange(true)){std::lock_guard lock(s.mutex);s.Flush();}
  return active;
}
double MCLAGraphicsPerformanceCaptureRemainingSeconds() {
  return Enabled()?std::max(0.,Capture().duration-Capture().Seconds()):-1;
}
void MCLAGraphicsNotePerformanceFrame(const MCLAPerformanceFrame* f) {
  if(!Enabled())return;
  auto& s=Capture();std::lock_guard lock(s.mutex);
  s.cpu<<f->frame<<','<<s.Seconds()<<','<<f->draws<<','<<f->failedTotal<<','<<f->resolves<<','
    <<f->sceneWidth<<','<<f->sceneHeight<<','<<f->outputWidth<<','<<f->outputHeight<<','
    <<f->rendererMilliseconds<<','<<f->nativeDrawMilliseconds<<','<<f->presentMilliseconds<<','
    <<f->drawableWaitMilliseconds<<','<<f->slotWaitMilliseconds<<','<<f->previousPacingMilliseconds<<','
    <<f->submissionThreadWallMilliseconds<<','<<f->submissionThreadCPUMilliseconds<<','
    <<f->uploadBytes<<','<<f->textureChecks<<','<<f->decodedTextures<<','
    <<f->cacheMaintenanceMilliseconds<<','<<f->inFlight<<','<<f->gpuErrors<<'\n';
  if(f->frame%120==0)s.Flush();
}
void MCLAGraphicsNotePerformanceGPU(uint64_t frame,double gpu,double queued,double driver) {
  if(!Enabled())return;
  auto& s=Capture();std::lock_guard lock(s.mutex);
  s.gpu<<frame<<','<<s.Seconds()<<','<<gpu<<','<<queued<<','<<driver<<'\n';
}
void MCLAGraphicsNotePerformancePresented(uint64_t frame,double seconds) {
  if(!Enabled())return;
  auto& s=Capture();std::lock_guard lock(s.mutex);
  s.present<<frame<<','<<s.Seconds()<<','<<seconds<<'\n';
}
}
void MCLAMacNoteCompile(const char* kind,uint64_t key,double milliseconds) {
  if(!Enabled())return;
  auto& s=Capture();std::lock_guard lock(s.mutex);
  s.compile<<s.Seconds()<<','<<kind<<','<<key<<','<<milliseconds<<'\n';
}
