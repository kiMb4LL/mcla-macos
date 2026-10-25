// SDL/CAMetalLayer host for the MCLA title-native renderer. GPL-3.0-or-later.
#include "mac_host.h"
#include "MCLAGraphicsFoundation.h"
#include "MCLABootstrapSubsystems.h"
#include "MCLADiagnostics.h"
#include "MCLAMetalDisplayModes.h"
#include <rex/logging.h>
#include <rex/cvar.h>
#include <rex/memory.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <AppKit/AppKit.h>
#import <IOKit/graphics/IOGraphicsTypes.h>
#include <bit>
#include <atomic>
#include <mutex>
#include <chrono>
#include <cmath>
#include <algorithm>
REXCVAR_DECLARE(int32_t,mcla_fps);
REXCVAR_DECLARE(bool,fullscreen);
REXCVAR_DEFINE_INT32(mcla_metal_texture_filter,4,"MCLA/Metal",
    "Material texture filtering: 0 guest, 1 bilinear, 2 trilinear 4x, 3 8x, 4 16x").range(0,4);
REXCVAR_DEFINE_DOUBLE(mcla_metal_material_lod_bias,-0.25,"MCLA/Metal",
    "Additional source-material mip bias; produced reflection and shadow targets are excluded").range(-2.0,2.0);
REXCVAR_DEFINE_INT32(mcla_metal_texture_validation_samples,64,"MCLA/Metal",
    "Bounded texture-content validation samples per mip and layer").range(8,128);
REXCVAR_DEFINE_BOOL(mcla_metal_aerial_light_fix,true,"MCLA/Metal",
    "High map-camera city lighting fallback; preserves normal driving shadows");
REXCVAR_DEFINE_BOOL(mcla_metal_minmax_src_alpha,true,"MCLA/Metal",
    "Emulate Xenos MIN/MAX source-alpha blending for light and reflection maps");
REXCVAR_DEFINE_STRING(mcla_metal_antialiasing,"off","MCLA/Metal",
    "Presentation anti-aliasing: off, fxaa or smaa; changes live in Display menu");
REXCVAR_DEFINE_STRING(mcla_metal_aspect,"auto","MCLA/Metal",
    "Camera aspect: auto, 16:9, 16:10, 21:9, 32:9 or 4:3; Display menu supports live previews");
REXCVAR_DEFINE_BOOL(mcla_metal_native_aspect,false,"MCLA/Metal",
    "Expand the camera to the display shape and render at physical panel density; restart required");
REXCVAR_DEFINE_BOOL(mcla_metal_diagnostics,false,"MCLA/Metal",
    "Enable bounded renderer rejection/texture diagnostics; no framebuffer capture by itself");
REXCVAR_DEFINE_BOOL(mcla_metal_guest_vertex_colors,true,"MCLA/Metal",
    "Honor guest packed-color fetch swizzles without an extra host red/blue exchange");
REXCVAR_DEFINE_BOOL(mcla_metal_prewarm,true,"MCLA/Metal",
    "Prepare local shader libraries on two background workers during startup");
REXCVAR_DEFINE_INT32(mcla_metal_render_height,720,"MCLA/Metal",
    "Internal scene height: 0 selects native density; Display menu supports live previews").range(0,4320);
namespace {
std::atomic<uint32_t> renderHeight{720},frameRate{30};
std::atomic<uint32_t> sceneWidth{1280},sceneHeight{720};
double panelScale=1.0;
std::atomic<bool> metalActive{false};
CAMetalLayer* layer;
SDL_MetalView view;
SDL_Window* window;
std::mutex resolutionMutex;
mcla::metal::DisplaySize outputPixels{1280,720};
int wantedResolution=0,appliedResolution=0;
unsigned wantedAspect=0,appliedAspect=0;
rex::memory::Memory* displayMemory=nullptr;
bool resolutionPreview=false;
double resolutionDeadline=0,lastDisplayResize=0;
double ResolutionTime() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
unsigned SavedAspect() {
  const auto value=REXCVAR_GET(mcla_metal_aspect);
  for(unsigned i=0;i<mcla::metal::kDisplayAspects.size();++i)
    if(value==mcla::metal::kDisplayAspects[i]) {
      if(i==0 && rex::cvar::GetFlagSource("mcla_metal_aspect")==rex::cvar::Source::kDefault &&
          !REXCVAR_GET(mcla_metal_native_aspect))return 1;
      return i;
    }
  return 0;
}
auto ResolutionChoices() { return mcla::metal::DisplayResolutionChoices(outputPixels,wantedAspect); }
mcla::metal::DisplaySize ResolutionSize(int height) {
  const auto choices=ResolutionChoices();
  if(height>0)for(size_t i=1;i<choices.size();++i)if(choices[i].height==uint32_t(height))return choices[i];
  return choices[0];
}
void RestoreConfirmedResolution() {
  wantedAspect=SavedAspect();wantedResolution=REXCVAR_GET(mcla_metal_render_height);
  resolutionPreview=false;resolutionDeadline=0;
}
void UpdatePreviewDeadline() {
  resolutionPreview=wantedResolution!=REXCVAR_GET(mcla_metal_render_height) || wantedAspect!=SavedAspect();
  resolutionDeadline=resolutionPreview?ResolutionTime()+15:0;
}
bool PatchCameraAspect(uint32_t width,uint32_t height) {
  if(!displayMemory || !height)return false;
  constexpr uint32_t address=0x8201E7EC;
  auto* value=displayMemory->TranslateVirtual<uint32_t*>(address);
  auto* heap=displayMemory->LookupHeap(address);uint32_t oldProtect=0;
  if(!value || !heap || !heap->Protect(address,4,
      rex::memory::kMemoryProtectRead|rex::memory::kMemoryProtectWrite,&oldProtect))return false;
  *value=__builtin_bswap32(std::bit_cast<uint32_t>(float(width)/height));
  heap->Protect(address,4,oldProtect);return true;
}
double PhysicalPanelScale() {
  NSWindow* nsWindow=(__bridge NSWindow*)SDL_GetPointerProperty(
      SDL_GetWindowProperties(window),SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,nullptr);
  NSScreen* screen=nsWindow.screen;double scale=1;
  const auto display=[screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
  auto modes=CGDisplayCopyAllDisplayModes(display,nullptr);
  if(modes && screen.frame.size.width>0)for(CFIndex i=0;i<CFArrayGetCount(modes);++i) {
    auto mode=(CGDisplayModeRef)CFArrayGetValueAtIndex(modes,i);
    if(CGDisplayModeGetIOFlags(mode)&kDisplayModeNativeFlag) {
      scale=double(CGDisplayModeGetPixelWidth(mode))/(screen.frame.size.width*screen.backingScaleFactor);
      break;
    }
  }
  if(modes)CFRelease(modes);return scale;
}
bool SDLCALL WindowEvent(void*, SDL_Event* event) {
  if(window && layer &&
      (event->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event->type==SDL_EVENT_WINDOW_DISPLAY_CHANGED) &&
      event->window.windowID==SDL_GetWindowID(window)) {
    int width=event->window.data1,height=event->window.data2;
    if(event->type==SDL_EVENT_WINDOW_DISPLAY_CHANGED) {
      panelScale=PhysicalPanelScale();SDL_GetWindowSizeInPixels(window,&width,&height);
    }
    const uint32_t w=std::max(1L,std::lround(width*panelScale));
    const uint32_t h=std::max(1L,std::lround(height*panelScale));
    layer.drawableSize=CGSizeMake(w,h);
    std::lock_guard lock(resolutionMutex);outputPixels={w,h};lastDisplayResize=ResolutionTime();
    const auto saved=mcla::metal::DisplayResolutionChoices(outputPixels,SavedAspect());
    const int savedHeight=REXCVAR_GET(mcla_metal_render_height);
    if(savedHeight && std::none_of(saved.begin()+1,saved.end(),[&](auto mode){return mode.height==uint32_t(savedHeight);}))
      rex::cvar::SetFlagByName("mcla_metal_render_height","0");
    const auto choices=ResolutionChoices();
    if(wantedResolution && std::none_of(choices.begin()+1,choices.end(),
        [&](auto mode){return mode.height==uint32_t(wantedResolution);})) {
      wantedResolution=0;UpdatePreviewDeadline();
    }
  }
  return true;
}
void Bind(void*) {
  if (layer) return;
  mcla::SetDiagnosticsEnabled(REXCVAR_GET(mcla_metal_diagnostics));
  int count=0;
  SDL_Window** windows=SDL_GetWindows(&count);
  if (count) window=windows[0];
  SDL_free(windows);
  if (!window) return;
  // macOS enters its fullscreen Space asynchronously. Freeze the internal
  // allocation only after that transition, not at the initial 1280x720 size.
  {
    // The SDK requests fullscreen while its window is still hidden. Cocoa
    // may decline that request on a background LaunchServices start. Retry
    // after showing/raising the window before freezing scene dimensions.
    if(REXCVAR_GET(fullscreen)) {
      SDL_RaiseWindow(window);
      if(!SDL_SetWindowFullscreen(window,true))
        REXLOG_WARN("MCLA native fullscreen request: {}",SDL_GetError());
    }
    if(!SDL_SyncWindow(window))
      REXLOG_WARN("MCLA display transition synchronization: {}",SDL_GetError());
    SDL_SetHint(SDL_HINT_VIDEO_METAL_AUTO_RESIZE_DRAWABLE,"0");
  }
  view=SDL_Metal_CreateView(window);
  if (!view) return;
  layer=(__bridge CAMetalLayer*)SDL_Metal_GetLayer(view);
  layer.device=MTLCreateSystemDefaultDevice();
  layer.pixelFormat=MTLPixelFormatBGRA8Unorm;
  layer.framebufferOnly=YES;
  layer.maximumDrawableCount=3;
  int width=0,height=0;
  SDL_GetWindowSizeInPixels(window,&width,&height);
  {
    // A scaled macOS desktop can have more backing pixels than the panel.
    // Query the native mode without changing the user's display settings.
    panelScale=PhysicalPanelScale();
    width=std::max(1L,std::lround(width*panelScale));
    height=std::max(1L,std::lround(height*panelScale));
  }
  layer.drawableSize=CGSizeMake(width,height);
  outputPixels={uint32_t(width),uint32_t(height)};
  wantedAspect=appliedAspect=SavedAspect();
  int selected=REXCVAR_GET(mcla_metal_render_height);
  if(selected>0) {
    const auto choices=ResolutionChoices();
    if(std::none_of(choices.begin()+1,choices.end(),[&](auto m){return m.height==uint32_t(selected);})) {
      selected=0;rex::cvar::SetFlagByName("mcla_metal_render_height","0");
      REXLOG_WARN("MCLA saved resolution is unavailable on this display; using AUTO");
    }
  }
  wantedResolution=appliedResolution=selected;
  const auto size=ResolutionSize(selected);
  sceneWidth=size.width;sceneHeight=size.height;renderHeight=720;
  REXLOG_INFO("MCLA Metal display mode: drawable={}x{}, scene={}x{}, aspect={}",
      width,height,size.width,size.height,mcla::metal::kDisplayAspects[wantedAspect]);
  SDL_AddEventWatch(WindowEvent,nullptr);
}
}
void MCLAConfigureMacDisplay(rex::memory::Memory* memory) {
  SDL_RunOnMainThread(Bind,nullptr,true);
  constexpr uint32_t address=0x8201E7EC;
  auto* value=memory->TranslateVirtual<uint32_t*>(address);
  if(!layer || !value || __builtin_bswap32(*value)!=0x3FE38E39u) {
    REXLOG_ERROR("MCLA display: camera constant validation failed; retaining 16:9");
    sceneWidth=1280;sceneHeight=720;return;
  }
  displayMemory=memory;
  if(!PatchCameraAspect(sceneWidth.load(),sceneHeight.load()))
    REXLOG_ERROR("MCLA display: camera constant is not writable");
  else REXLOG_INFO("MCLA camera aspect validated: {:.6f}",double(sceneWidth.load())/sceneHeight.load());
}
bool MCLAMacPrewarmEnabled() { return REXCVAR_GET(mcla_metal_prewarm); }
bool MCLAMacNativeDisplayDefault() {
  return [NSBundle.mainBundle.infoDictionary[@"MCLANativeDisplay"] boolValue];
}
void MCLAMacPreviewResolution(int height) {
  std::lock_guard lock(resolutionMutex);
  const auto choices=ResolutionChoices();
  if(height<0 || (height && std::none_of(choices.begin()+1,choices.end(),
      [&](auto m){return m.height==uint32_t(height);})))return;
  wantedResolution=height;UpdatePreviewDeadline();
}
void MCLAMacPreviewAspect(unsigned aspect) {
  std::lock_guard lock(resolutionMutex);
  if(aspect>=mcla::metal::kDisplayAspects.size())return;
  wantedAspect=aspect;
  const auto choices=ResolutionChoices();
  if(wantedResolution && std::none_of(choices.begin()+1,choices.end(),
      [&](auto m){return m.height==uint32_t(wantedResolution);}))wantedResolution=0;
  UpdatePreviewDeadline();
}
bool MCLAMacConfirmResolution() {
  std::lock_guard lock(resolutionMutex);
  if(!resolutionPreview || appliedResolution!=wantedResolution || appliedAspect!=wantedAspect ||
      ResolutionTime()>=resolutionDeadline)return false;
  rex::cvar::SetFlagByName("mcla_metal_render_height",std::to_string(wantedResolution));
  rex::cvar::SetFlagByName("mcla_metal_aspect",mcla::metal::kDisplayAspects[wantedAspect]);
  rex::cvar::SetFlagByName("mcla_metal_native_aspect",wantedAspect==0?"true":"false");
  resolutionPreview=false;resolutionDeadline=0;
  REXLOG_INFO("MCLA resolution confirmed: height={} aspect={}",wantedResolution,
      mcla::metal::kDisplayAspects[wantedAspect]);return true;
}
void MCLAMacCancelResolution() {
  std::lock_guard lock(resolutionMutex);RestoreConfirmedResolution();
}
int MCLAMacResolutionOption() {
  std::lock_guard lock(resolutionMutex);return wantedResolution;
}
unsigned MCLAMacAspectOption() {
  std::lock_guard lock(resolutionMutex);return wantedAspect;
}
int MCLAMacResolutionCountdown() {
  std::lock_guard lock(resolutionMutex);
  return resolutionPreview?std::max(1,int(std::ceil(resolutionDeadline-ResolutionTime()))):0;
}
int MCLAMacResolutionChoiceCount() {
  std::lock_guard lock(resolutionMutex);return int(ResolutionChoices().size());
}
int MCLAMacResolutionChoiceHeight(int index) {
  std::lock_guard lock(resolutionMutex);const auto choices=ResolutionChoices();
  return index>0 && index<int(choices.size())?int(choices[index].height):0;
}
std::string MCLAMacResolutionLabel(int height) {
  std::lock_guard lock(resolutionMutex);const auto size=ResolutionSize(height);
  return (height==0?std::string("AUTO "):std::string())+std::to_string(size.width)+" X "+std::to_string(size.height);
}
bool MCLAMacNextResolution(MCLAMacResolutionChange& change) {
  std::lock_guard lock(resolutionMutex);
  if(resolutionPreview && ResolutionTime()>=resolutionDeadline) {
    RestoreConfirmedResolution();REXLOG_INFO("MCLA resolution preview expired; restoring confirmed mode");
  }
  if(ResolutionTime()-lastDisplayResize<.25)return false;
  const auto size=ResolutionSize(wantedResolution);
  if(wantedResolution==appliedResolution && wantedAspect==appliedAspect &&
      size.width==sceneWidth.load() && size.height==sceneHeight.load())return false;
  change={size.width,size.height,wantedResolution,wantedAspect};return true;
}
bool MCLAMacFinishResolution(const MCLAMacResolutionChange& change,bool success) {
  std::lock_guard lock(resolutionMutex);
  if(success && PatchCameraAspect(change.width,change.height)) {
    sceneWidth=change.width;sceneHeight=change.height;renderHeight=720;
    appliedResolution=change.option;appliedAspect=change.aspect;
    if(resolutionPreview && wantedResolution==change.option && wantedAspect==change.aspect)
      resolutionDeadline=ResolutionTime()+15;
    REXLOG_INFO("MCLA live scene resolution applied: {}x{} aspect={}",change.width,change.height,
        mcla::metal::kDisplayAspects[change.aspect]);return true;
  }
  RestoreConfirmedResolution();
  REXLOG_ERROR("MCLA live resolution change failed; retaining previous working scene");return false;
}
void MCLASetMacMetalFrameRate(uint32_t rate) {
  frameRate.store(rate,std::memory_order_relaxed);
  if(layer)layer.displaySyncEnabled=rate!=0;
}
bool MCLAMacMetalActive() { return metalActive.load(std::memory_order_relaxed); }
void MCLASetMacMetalActive(bool active) {
  metalActive.store(active,std::memory_order_relaxed);
  const int fps=REXCVAR_GET(mcla_fps);
  frameRate.store(fps==0 || fps==60 || fps==120 ? uint32_t(fps) : 30,std::memory_order_relaxed);
}
extern "C" {
void* MCLAGraphicsBoundMetalLayer() {
  if (!layer) SDL_RunOnMainThread(Bind,nullptr,true);
  return (__bridge void*)layer;
}
bool MCLAGraphicsBoundLayerSize(uint32_t* width,uint32_t* height) {
  if (!layer) return false;
  *width=uint32_t(layer.drawableSize.width);*height=uint32_t(layer.drawableSize.height);return true;
}
bool MCLAGraphicsApplicationActive() { return true; }
bool MCLAGraphicsWaitForApplicationActive() { return true; }
uint32_t MCLAGraphicsRenderHeight() { return renderHeight.load(std::memory_order_relaxed); }
void MCLAGraphicsGuestVideoSize(uint32_t* width,uint32_t* height) {
  *width=sceneWidth.load();*height=sceneHeight.load();
}
uint32_t MCLAGraphicsFrameRate() { return frameRate.load(std::memory_order_relaxed); }
bool MCLAGraphicsFSREnabled() { return false; }
bool MCLAGraphicsDepthOfFieldDisabled() { return false; }
uint32_t MCLAGraphicsVisualExperiments() {
  // The title HUD fetch already emits .zyxw. Match the reference renderer's
  // packed-color option. At native aspect, complete background/fade quads
  // must cover the whole scene; only authored HUD/menu widgets stay 16:9.
  return (REXCVAR_GET(mcla_metal_guest_vertex_colors) ? 1u : 0u) |
         2u;
}
void MCLAGraphicsNoteMetalSubmission() {}
void MCLAGraphicsNoteMetalCompletion(bool presented) {
  if (!presented) return;
  using Clock=std::chrono::steady_clock;
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  static auto start=Clock::now();
  static unsigned frames=0;
  if (++frames==120) {
    const auto now=Clock::now();
    const double seconds=std::chrono::duration<double>(now-start).count();
    REXLOG_INFO("MCLA native Metal: {:.2f} completed frames/s (120 GPU completions)",120/seconds);
    frames=0;start=now;
  }
}
void MCLAGraphicsNoteGPUTime(double) {}
void MCLAGraphicsNoteDisplayPresentation(double seconds) {
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  static double first=0;
  static uint64_t frames=0;
  if (!first) first=seconds;
  if (++frames==120 && seconds>first) {
    REXLOG_INFO("MCLA native Metal display: {:.2f} FPS (119 display intervals)",119/(seconds-first));
    frames=0;first=0;
  }
}
// The iOS performance-overlay collector is not part of the macOS adapter.
// Its capture-active query above stays false; no diagnostic snapshots occur.
void MCLAGraphicsNoteGPUPasses(const MCLAGPUPassTiming*,uint32_t) {}
}
uint64_t MCLAVirtualGamepadButtonEdgeCount() { return 0; } // SDL owns physical input.
void MCLAPublishRuntimeGpuTelemetry(const char* text) { REXLOG_DEBUG("{}",text); }

bool MCLAMacFXAAEnabled() { return REXCVAR_GET(mcla_metal_antialiasing)=="fxaa"; }

unsigned MCLAMacTextureFilter() { return unsigned(REXCVAR_GET(mcla_metal_texture_filter)); }
float MCLAMacMaterialLodBias() { return float(REXCVAR_GET(mcla_metal_material_lod_bias)); }
unsigned MCLAMacTextureValidationSamples() { return unsigned(REXCVAR_GET(mcla_metal_texture_validation_samples)); }

unsigned MCLAMacAntialiasingMode() { const auto mode=REXCVAR_GET(mcla_metal_antialiasing);return mode=="smaa"?2u:mode=="fxaa"?1u:0u; }

const char* MCLAMacSettingsFileName() {
  static const std::string name=[] {
    id value=NSBundle.mainBundle.infoDictionary[@"MCLASettingsFile"];
    if([value isKindOfClass:NSString.class]) {
      NSString* file=value;
      if(file.length<80 && [file hasSuffix:@".toml"] &&
          [file rangeOfString:@"/"].location==NSNotFound &&
          [file rangeOfString:@".."].location==NSNotFound)
        return std::string(file.UTF8String);
    }
    return std::string("metal-beta.toml");
  }();
  return name.c_str();
}

bool MCLAMacMinMaxAlphaFixEnabled() { return REXCVAR_GET(mcla_metal_minmax_src_alpha); }

bool MCLAMacAerialLightingFixEnabled() { return REXCVAR_GET(mcla_metal_aerial_light_fix); }
