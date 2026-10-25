#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>

namespace mcla::metal {
// Snapshot actual decoded blocks, including mip and array/cube layers. This
// bounds recurring validation cost; it is a backstop, not a complete write watch.
struct TextureBlockSample {
  uint32_t address = 0;
  uint32_t size = 0;
  std::array<uint8_t, 16> bytes{};
};
constexpr bool SampleTextureBlock(uint64_t block, uint64_t total, unsigned count=8) {
  if (!total || block >= total || !count) return false;
  if(count==1)return block==0;
  if (total <= count) return true;
  // Invert floor((total-1)*i/(count-1)) instead of scanning every sample
  // for every decoded block. Wide arithmetic keeps the selection exact.
  using Wide = unsigned __int128;
  const auto i = (Wide(block)*(count-1)+(total-2))/(total-1);
  return i<count && Wide(total-1)*i/(count-1)==block;
}
template <typename Read>
bool TextureSamplesMatch(std::span<const TextureBlockSample> samples, Read read) {
  for (const auto &s : samples) {
    if (!s.size || s.size > s.bytes.size()) return false;
    const auto *current = read(s.address, s.size);
    if (!current || std::memcmp(current, s.bytes.data(), s.size)) return false;
  }
  return true;
}
}
