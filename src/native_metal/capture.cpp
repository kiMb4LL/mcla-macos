// GPL-3.0-or-later. MCLA native Metal shader capture preparation.
// Descriptor decoding/file layout adapted from MCLA-4iOS; see UPSTREAM.txt.
#include "generated/default/mcla_init.h"
#include "shader_identity.h"
#ifdef MCLA_NATIVE_METAL
#include "mcla_metal_shader_info.h"
#include "exact_identity_cache.h"
#endif

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <iterator>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>
#include <fmt/format.h>

REXCVAR_DEFINE_STRING(mcla_native_capture, "", "MCLA/Metal",
                      "Opt-in local native shader/ABI capture directory; does not enable Metal");
REXCVAR_DEFINE_INT32(mcla_native_capture_seconds, 90, "MCLA/Metal",
                     "Stop collecting new native shader pairs after this many seconds").range(1, 600);

REXCVAR_DEFINE_BOOL(mcla_native_identity_cache, true, "MCLA/Metal",
                    "Reuse shader identities only after exact full-content comparison");

namespace {
using Bytes = std::vector<uint8_t>;
struct Program {
  uint64_t identity = 0, source_identity = 0;
  uint32_t descriptor = 0, elements = 0, interpolators = 0, outputs = 0;
  Bytes code, normalized_code, element_table, interpolator_table, definitions;
};

uint64_t IdentityHash(const Bytes& bytes) {
#ifdef MCLA_NATIVE_METAL
  static const bool enabled=REXCVAR_GET(mcla_native_identity_cache);
  if(enabled) {
    thread_local mcla::native_gfx::ExactIdentityCache cache;
    return cache.Get(bytes);
  }
#endif
  return mcla::native_gfx::Fnv1a64(bytes.data(),bytes.size());
}

bool Readable(uint64_t address, uint64_t size) {
  if (address < 0x1000 || !size || address + size > 0x100000000ull) return false;
  auto* runtime = rex::Runtime::instance();
  auto* memory = runtime ? runtime->memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(uint32_t(address)) : nullptr;
  return heap && heap->QueryRangeAccess(uint32_t(address), uint32_t(address + size - 1)) !=
      rex::memory::PageAccess::kNoAccess;
}

bool Read32(const uint8_t* base, uint64_t address, uint32_t& value) {
  if (!Readable(address, 4)) return false;
  std::memcpy(&value, rex::memory::GuestPtr(const_cast<uint8_t*>(base), uint32_t(address)), 4);
  value = __builtin_bswap32(value);
  return true;
}

bool Table(const uint8_t* base, uint64_t address, uint32_t count, Bytes& output, uint32_t mask = UINT32_MAX) {
  if (!count) { output.clear(); return true; }
  if (count > 64 || !Readable(address, uint64_t(count) * 4)) return false;
  output.resize(size_t(count) * 4);
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t word;
    std::memcpy(&word, rex::memory::GuestPtr(const_cast<uint8_t*>(base), uint32_t(address + i * 4)), 4);
    word = __builtin_bswap32(word) & mask;
    for (unsigned byte = 0; byte < 4; ++byte) output[i * 4 + byte] = uint8_t(word >> (byte * 8));
  }
  return true;
}

bool Decode(const uint8_t* base, uint32_t object, bool pixel,
            uint32_t pixel_object, Program& output) {
  if (!object) return true;
  uint32_t object_base = 0, offset = 0, relative = 0, size = 0;
  if (pixel) {
    if (!Read32(base, uint64_t(object) + 64, offset) ||
        !Read32(base, uint64_t(object) + 24, object_base)) return false;
    const uint64_t descriptor = uint64_t(object) + offset + 40;
    if (descriptor > UINT32_MAX) return false;
    output.descriptor = uint32_t(descriptor);
  } else {
    uint32_t flags = 0;
    unsigned variant = !pixel_object && Read32(base, uint64_t(object) + 872, flags) &&
        (flags & 0x20) ? 1 : 0;
    if (!Read32(base, uint64_t(object) + 896 + 8 * variant, offset) || !offset ||
        !Read32(base, uint64_t(object) + 32, object_base)) return false;
    const uint64_t descriptor = uint64_t(object) + offset + 872;
    if (descriptor > UINT32_MAX) return false;
    output.descriptor = uint32_t(descriptor);
  }
  if (!Read32(base, output.descriptor, relative) ||
      !Read32(base, uint64_t(output.descriptor) + 4, size) ||
      !size || size > 64 * 1024 || size % 12 != 0 ||
      !Readable(uint64_t(object_base) + relative, size)) return false;
  // Apple Silicon uses a 16 KiB host page. The SDK offsets the 0xE0
  // physical alias by 4 KiB; plain base + guest_address reads another shader.
  const uint8_t* bytes = rex::memory::GuestPtr(const_cast<uint8_t*>(base), object_base + relative);
  output.code.assign(bytes, bytes + size);
  // Capture is authoritative: do not use the pointer/first/last-word memo,
  // which cannot detect changed interior bytes after a resource is reused.
  output.normalized_code = output.code;
  mcla::native_gfx::NormalizeVertexFetches(output.normalized_code.data(), output.normalized_code.size());
  output.identity = IdentityHash(output.normalized_code);
  // Shader-owned definition table, independently located from the runtime
  // microcode descriptor. Capture real loop constants, not guessed values.
  uint32_t definition_relative = 0, definition_bytes = 0;
  const uint64_t object_header = uint64_t(object) + (pixel ? 40 : 872);
  if (Read32(base, object_header + 20, definition_relative) && definition_relative) {
    const uint64_t definition_address = object_header + definition_relative;
    if (!Read32(base, definition_address + 16, definition_bytes) ||
        definition_bytes > 65536 || !Readable(definition_address, 20ull + definition_bytes))
      return false;
    const auto* definitions = rex::memory::GuestPtr(const_cast<uint8_t*>(base), uint32_t(definition_address));
    output.definitions.assign(definitions, definitions + 20 + definition_bytes);
  }
  uint32_t info = 0;
  if (!Read32(base, uint64_t(output.descriptor) + 20, info)) return false;
  output.interpolators = (info >> 5) & 31;
  if (pixel) {
    if (!Read32(base, uint64_t(output.descriptor) + 28, output.outputs)) return false;
    return Table(base, uint64_t(output.descriptor) + 32, output.interpolators,
                 output.interpolator_table, 0xFFF);
  }
  uint32_t field18 = 0;
  if (!Read32(base, uint64_t(output.descriptor) + 24, field18) || field18 > 1024 ||
      !Read32(base, uint64_t(output.descriptor) + 28, output.elements) ||
      output.elements > 64) return false;
  const uint64_t elements = uint64_t(output.descriptor) + (uint64_t(field18) + 9) * 4;
  return Table(base, elements, output.elements, output.element_table, 0xFFFFF) &&
      Table(base, elements + uint64_t(output.elements) * 4, output.interpolators,
            output.interpolator_table, 0xFFF);
}

uint64_t VariantIdentity(Program& program) {
  if (!program.identity) return 0;
  program.source_identity = program.identity;
  Bytes bytes = std::move(program.normalized_code);
  for (uint32_t field : {program.elements, program.interpolators, program.outputs})
    for (unsigned byte = 0; byte < 4; ++byte) bytes.push_back(uint8_t(field >> (byte * 8)));
  bytes.insert(bytes.end(), program.element_table.begin(), program.element_table.end());
  bytes.insert(bytes.end(), program.interpolator_table.begin(), program.interpolator_table.end());
  bytes.insert(bytes.end(), program.definitions.begin(), program.definitions.end());
  return IdentityHash(bytes);
}

void WriteExact(const std::filesystem::path& path, const Bytes& bytes, bool microcode = false) {
  if (std::filesystem::exists(path)) {
    std::ifstream file(path, std::ios::binary);
    Bytes previous((std::istreambuf_iterator<char>(file)), {});
    if (previous != bytes) {
      if (microcode) {
        Bytes normalized = bytes;
        mcla::native_gfx::NormalizeVertexFetches(previous.data(), previous.size());
        mcla::native_gfx::NormalizeVertexFetches(normalized.data(), normalized.size());
        if (previous == normalized) return;  // Guest declaration patched fetch payload only.
      }
      std::ofstream conflict(path.string() + ".conflict", std::ios::binary);
      conflict.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
      throw std::runtime_error("Conflicting shader/ABI capture: " + path.string());
    }
    return;
  }
  std::ofstream file(path, std::ios::binary);
  file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  file.flush();
  if (!file) throw std::runtime_error("Cannot write capture: " + path.string());
}

void Capture(const uint8_t* base, uint32_t device) {
  static const std::string directory = REXCVAR_GET(mcla_native_capture);
  if (directory.empty()) return;
  using Clock = std::chrono::steady_clock;
  static const auto started = Clock::now();
  if (Clock::now() - started > std::chrono::seconds(REXCVAR_GET(mcla_native_capture_seconds))) return;
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  static std::unordered_set<std::string> pairs;
  if (pairs.size() >= 4096) return;
  uint32_t vs_object = 0, ps_object = 0;
  if (!Read32(base, uint64_t(device) + 12696, vs_object) ||
      !Read32(base, uint64_t(device) + 12692, ps_object)) return;
  Program vs, ps;
  if (!Decode(base, vs_object, false, ps_object, vs) ||
      !Decode(base, ps_object, true, ps_object, ps) || !vs.identity) return;
  vs.identity = VariantIdentity(vs);
  ps.identity = VariantIdentity(ps);
  const std::string vertex = fmt::format("{:016X}", vs.identity);
  const std::string pixel = fmt::format("{:016X}", ps.identity);
  if (!pairs.insert(vertex + pixel).second) return;
  const auto root = std::filesystem::path(directory);
  std::filesystem::create_directories(root / "shaders");
  std::filesystem::create_directories(root / "metadata");
  WriteExact(root / "shaders" / ("vs-" + vertex + ".bin"), vs.code, true);
  WriteExact(root / "metadata" / ("vs-elements-" + vertex + ".bin"), vs.element_table);
  WriteExact(root / "metadata" / ("vs-interpolators-" + vertex + ".bin"), vs.interpolator_table);
  WriteExact(root / "metadata" / ("vs-definitions-" + vertex + ".bin"), vs.definitions);
  if (ps.identity) {
    WriteExact(root / "shaders" / ("ps-" + pixel + ".bin"), ps.code, true);
    WriteExact(root / "metadata" / ("ps-interpolators-" + pixel + ".bin"), ps.interpolator_table);
    WriteExact(root / "metadata" / ("ps-definitions-" + pixel + ".bin"), ps.definitions);
  }
  std::ofstream manifest(root / "manifest.jsonl", std::ios::app);
  manifest << fmt::format("{{\"vs\":\"{}\",\"ps\":\"{}\",\"vs_bytes\":{},\"ps_bytes\":{},"
                         "\"vs_elements\":{},\"vs_interpolators\":{},\"ps_interpolators\":{},\"ps_outputs\":{},"
                         "\"vs_source\":\"{:016X}\",\"ps_source\":\"{:016X}\"}}\n",
                         vertex, pixel, vs.code.size(), ps.code.size(), vs.elements,
                         vs.interpolators, ps.interpolators, ps.outputs, vs.source_identity, ps.source_identity);
  manifest.flush();
  if (!manifest) throw std::runtime_error("Cannot write native shader manifest");
  REXLOG_INFO("Native Metal preparation: captured shader pair {} / {} ({} total)",
              vertex, pixel, pairs.size());
}

void CaptureSafely(const uint8_t* base, uint32_t device) {
  static std::atomic<bool> failed{false};
  if (failed.load(std::memory_order_relaxed)) return;
  try { Capture(base, device); }
  catch (const std::exception& error) {
    // Preserve game execution if optional diagnostic output fails.
    if (!failed.exchange(true, std::memory_order_relaxed))
      REXLOG_ERROR("Native shader capture stopped: {}", error.what());
  }
}
}  // namespace

// Shared variant decoder used by the experimental native draw adapter.
bool MCLAGetNativeProgramKeys(const uint8_t* base, uint32_t device,
                             uint64_t* vertex, uint64_t* pixel) {
  uint32_t vs_object = 0, ps_object = 0;
  Program vs, ps;
  if (!Read32(base, uint64_t(device) + 12696, vs_object) ||
      !Read32(base, uint64_t(device) + 12692, ps_object) ||
      !Decode(base, vs_object, false, ps_object, vs) ||
      !Decode(base, ps_object, true, ps_object, ps)) return false;
  *vertex = VariantIdentity(vs); *pixel = VariantIdentity(ps);
#ifdef MCLA_NATIVE_METAL
  static const std::unordered_set<uint64_t> known = [] {
    std::unordered_set<uint64_t> keys{0};
    for (const auto& shader : kMCLAMetalShaders) keys.insert(shader.key);
    return keys;
  }();
  // Optional diagnostics write only previously unseen programs; normal Metal
  // draws never perform capture I/O. The capture CVar remains opt-in.
  if (!known.contains(*vertex) || !known.contains(*pixel)) CaptureSafely(base, device);
#endif
  return *vertex != 0;
}

#ifndef MCLA_NATIVE_METAL
// Strong wrappers replace ReXGlue's weak public thunks; __imp__ remains the
// original generated entry point. The guest PM4/Vulkan renderer stays active.
#define MCLA_CAPTURE_DRAW(name) \
  extern "C" REX_FUNC(__imp__##name); \
  extern "C" REX_FUNC(name) { \
    CaptureSafely(base, ctx.r3.u32); \
    __imp__##name(ctx, base); \
  }
MCLA_CAPTURE_DRAW(sub_8241D230)
MCLA_CAPTURE_DRAW(sub_8241D620)
MCLA_CAPTURE_DRAW(sub_8241D220)

#endif
