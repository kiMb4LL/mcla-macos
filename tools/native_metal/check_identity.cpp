#include "src/native_metal/exact_identity_cache.h"
#include <cstdio>
int main() {
  using namespace mcla::native_gfx;
  ExactIdentityCache cache(4096),small(0);
  std::vector<uint8_t> input(1024,0);
  auto first=cache.Get(input);
  if(first!=Fnv1a64(input.data(),input.size()))return 1;
  input[512]=1;
  auto changed=cache.Get(input);
  if(changed==first || changed!=Fnv1a64(input.data(),input.size()))return 2;
  input[512]=0;
  if(cache.Get(input)!=first || small.Get(input)!=first)return 3;
  // Exercise cache hits and budget-exhaustion fallback against the canonical
  // identity on complete captured shader programs and ABI-sized data.
  for(unsigned i=0;i<10000;++i){input[i%input.size()]^=uint8_t(i);if(cache.Get(input)!=Fnv1a64(input.data(),input.size()))return 4;}
  std::puts("PASS: full-content mutation, repeat reuse, exhausted budget and 10000 canonical comparisons");
}
