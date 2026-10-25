#!/bin/bash
# The SDK stages the Vulkan loader, MoltenVK ICD and GPU plugin on linking.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/out/build/mac-arm64-release"
die() { printf 'error: %s\n' "$*" >&2; exit 1; }
[ "$(uname -s)" = Darwin ] || die 'macOS required'
[ -x "$build/mcla" ] || die 'build first: ./scripts/make_macos.sh --iso "/path/to/your.iso"'
for file in librexruntime.dylib librexgpu-xenos.dylib vulkan/lib/libvulkan.1.dylib \
    vulkan/lib/libMoltenVK.dylib vulkan/share/vulkan/icd.d/MoltenVK_icd.json; do
  [ -f "$build/$file" ] || die "missing runtime file: $build/$file; rebuild the game"
done
# Restrict discovery to the SDK's matching MoltenVK instead of an unrelated
# globally installed Vulkan driver. Pass other game options through verbatim.
export VK_DRIVER_FILES="$build/vulkan/share/vulkan/icd.d/MoltenVK_icd.json"
export VK_ICD_FILENAMES="$VK_DRIVER_FILES"
# Keep Metal encoding / drawable waits out of the caller's Vulkan queue lock.
# Explicit user overrides remain available for comparison and diagnosis.
export MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS="${MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS:-0}"
cd "$root"
exec "$build/mcla" --mcla_gpu_backend=vulkan --input_backend=sdl --mcla_button_prompts=xbox \
  --hid_mappings_file="$root/config/gamecontrollerdb.txt" "$@"
