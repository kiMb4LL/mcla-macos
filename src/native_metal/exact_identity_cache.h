#pragma once
#include "shader_identity.h"
#define XXH_INLINE_ALL
#include <xxhash.h>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace mcla::native_gfx {
// The fast hash selects a bucket only. A complete byte comparison decides
// reuse, so interior mutations and collisions cannot reuse another identity.
class ExactIdentityCache {
  struct Entry { std::vector<uint8_t> bytes; uint64_t identity; };
  std::unordered_map<uint64_t,std::vector<Entry>> buckets_;
  size_t bytes_=0, budget_;
public:
  explicit ExactIdentityCache(size_t budget=32*1024*1024):budget_(budget) {}
  uint64_t Get(const std::vector<uint8_t>& bytes) {
    const auto key=XXH3_64bits(bytes.data(),bytes.size());
    auto found=buckets_.find(key);
    if(found!=buckets_.end()) for(const auto& entry:found->second)
      if(entry.bytes==bytes)return entry.identity;
    const auto identity=Fnv1a64(bytes.data(),bytes.size());
    if(bytes.size()<=budget_-bytes_ && buckets_.size()<8192) {
      buckets_[key].push_back({bytes,identity});bytes_+=bytes.size();
    }
    return identity;
  }
};
}
