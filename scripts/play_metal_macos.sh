#!/bin/bash
# Title-native MCLA Metal renderer; does not create a Vulkan/MoltenVK GPU.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/out/build/mac-arm64-release"
[ -x "$build/mcla" ] || { echo 'error: build MCLA with MCLA_NATIVE_METAL=ON first' >&2; exit 1; }
grep -q '^MCLA_NATIVE_METAL:BOOL=ON$' "$build/CMakeCache.txt" || {
  echo 'error: this build does not contain the native Metal adapter' >&2; exit 1;
}
cd "$root"
exec "$build/mcla" --mcla_gpu_backend=metal --input_backend=sdl --mcla_button_prompts=xbox \
  --hid_mappings_file="$root/config/gamecontrollerdb.txt" "$@"
