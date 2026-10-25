// macOS adapter for the title-native MCLA-4iOS draw boundary. GPL-3.0-or-later.
#include "mac_host.h"
#include "MCLANativeTitleBridge.h"
#include "MCLANativeRenderer.h"
void MCLANativeTitleBridgeDraw(const uint8_t* base, uint32_t device,
    uint32_t primitive, uint32_t count, uint32_t start, int32_t baseVertex, bool indexed) {
  uint64_t vs=0, ps=0;
  if (MCLAGetNativeProgramKeys(base, device, &vs, &ps))
    MCLANativeDraw(base, device, primitive, count, start, baseVertex, indexed, 0, 0, vs, ps);
}
void MCLANativeTitleBridgeInlineDraw(const uint8_t* base, uint32_t device,
    uint32_t primitive, uint32_t count, uint32_t stride, uint32_t buffer) {
  uint64_t vs=0, ps=0;
  if (MCLAGetNativeProgramKeys(base, device, &vs, &ps))
    MCLANativeDraw(base, device, primitive, count, 0, 0, false, stride, buffer, vs, ps);
}
// Native tiling/resolve commands are submitted by the hooks directly. These
// upstream observer callbacks intentionally do no second submission/capture.
void MCLANativeTitleBridgeBeginTiling(uint32_t, uint32_t, uint32_t) {}
void MCLANativeTitleBridgeEndTiling(uint32_t, uint32_t, uint32_t) {}
void MCLANativeTitleBridgeFrameEnd(uint32_t) {}
