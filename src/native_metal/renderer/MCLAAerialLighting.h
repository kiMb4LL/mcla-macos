#pragma once
#include <cmath>
#include <cstdint>
namespace mcla::metal {
// Scoped fallback for the observed city material in the high, near-vertical
// map camera. This bypasses the collector, not the material's sun/ambient math.
inline bool UseAerialLightingFallback(uint64_t psHash,float cameraHeight,
                                     float viewDown,bool enabled) {
  return enabled && psHash==0x15953A3E036B16DBull &&
      std::isfinite(cameraHeight) && std::isfinite(viewDown) &&
      cameraHeight>2048.f && std::abs(viewDown)>.95f;
}
}
