#!/bin/bash
# Build MCLA for Apple Silicon using pinned Vulkan and MoltenVK 1.4.2.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="$root/third_party/rexglue-sdk"
sdk_commit=f5337cdc947ff6d4c4196737e2c807a48f2a1fc2
install="$sdk/out/install/mac-arm64"
logs="$root/out/logs"
iso=""
mode=build
play=0
native_metal=auto
jobs="${MCLA_BUILD_JOBS:-4}"

usage() {
  cat <<'EOF'
Usage: ./scripts/make_macos.sh [options]
  --iso PATH    Extract/resume extraction of your Xbox 360 Complete Edition ISO
  --check       Check local build tools only; no downloads or build
  --prepare     Download and patch the pinned SDK only (Git required)
  --sdk-only    Build/install the SDK without requiring game data
  --jobs N      Maximum concurrent build jobs (default: 4)
  --metal       Build the native Metal adapter (requires prepared local shaders)
  --vulkan      Build the original Vulkan/MoltenVK adapter
  --play        Launch after a successful game build
  --help        Show this help

Requires an Apple Silicon Mac, CMake >=3.25, Ninja, Python 3 and a Clang
toolchain with C++23 and macOS frameworks. Xcode is recommended. Example:
  ./scripts/make_macos.sh --iso "/path/to/your.iso" --play
Each invocation reconfigures and incrementally builds; logs are in out/logs/.
EOF
}
fail() { printf 'error: %s\n' "$*" >&2; exit 1; }
while [ "$#" -gt 0 ]; do
  case "$1" in
    --iso|--jobs)
      [ "$#" -ge 2 ] || fail "$1 needs a value"
      if [ "$1" = --iso ]; then iso="$2"; else jobs="$2"; fi
      shift 2 ;;
    --check) mode=check; shift ;;
    --prepare) mode=prepare; shift ;;
    --sdk-only) mode=sdk; shift ;;
    --play) play=1; shift ;;
    --metal) native_metal=ON; shift ;;
    --vulkan) native_metal=OFF; shift ;;
    --help|-h) usage; exit 0 ;;
    *) fail "unknown option: $1 (see --help)" ;;
  esac
done
case "$jobs" in ''|*[!0-9]*|0) fail '--jobs must be a positive integer' ;; esac
[ "$(uname -s)" = Darwin ] || fail 'this script requires macOS'
[ "$(uname -m)" = arm64 ] || fail 'run in a native Apple Silicon terminal, outside Rosetta'
command -v git >/dev/null || fail 'Git is missing'

check_tools() {
  local missing=0 tool
  for tool in cmake ninja python3 xcrun; do
    if ! command -v "$tool" >/dev/null; then
      printf 'missing: %s\n' "$tool" >&2
      missing=1
    fi
  done
  [ "$missing" -eq 0 ] || fail 'install build tools, e.g. brew install cmake ninja python'
  python3 -c 'import re, subprocess, sys; v=re.search(r"(\d+)\.(\d+)", subprocess.check_output(["cmake", "--version"], text=True)); sys.exit(0 if v and tuple(map(int,v.groups())) >= (3,25) else "CMake 3.25+ required")'
  cc="$(xcrun --find clang)"
  cxx="$(xcrun --find clang++)"
  sysroot="$(xcrun --sdk macosx --show-sdk-path)"
  local probe
  probe="$(mktemp -d "${TMPDIR:-/tmp}/mcla-toolchain.XXXXXX")"
  # Check the actual compiler/SDK pair, rather than requiring Xcode.app even
  # when the selected Command Line Tools supply everything the CMake build uses.
  if ! printf '#include <format>\nint main(){return std::format("{}", 42) == "42" ? 0 : 1;}\n' |
      "$cxx" -isysroot "$sysroot" -std=c++23 -arch arm64 -x c++ - -o "$probe/cxx"; then
    rm -rf "$probe"
    fail 'C++23 toolchain check failed; select a current Xcode/Command Line Tools SDK'
  fi
  if ! "$probe/cxx"; then
    rm -rf "$probe"
    fail 'C++23 runtime check failed'
  fi
  if ! printf '#import <Metal/Metal.h>\n#import <QuartzCore/QuartzCore.h>\nint main(){return 0;}\n' |
      "$cxx" -isysroot "$sysroot" -arch arm64 -x objective-c++ - -framework Metal -framework QuartzCore -o "$probe/metal"; then
    rm -rf "$probe"
    fail 'macOS Metal framework check failed; select a current Xcode SDK'
  fi
  rm -rf "$probe"
  printf 'Toolchain OK: %s\n' "$("$cxx" --version | head -n 1)"
}

if [ "$mode" != prepare ]; then check_tools; fi
if [ "$mode" = check ]; then exit 0; fi
if [ "$play" -eq 1 ] && [ "$mode" != build ]; then fail '--play requires a game build'; fi
if [ -n "$iso" ] && [ ! -f "$iso" ]; then fail "ISO not found: $iso"; fi
if [ -n "$iso" ]; then iso="$(cd "$(dirname "$iso")" && pwd)/$(basename "$iso")"; fi
mkdir -p "$logs"
export CLANG_MODULE_CACHE_PATH="$root/out/clang-module-cache"
export CPM_SOURCE_CACHE="$sdk/out/cpm-cache"
run() {
  local name="$1"; shift
  printf '\n==> %s (log: %s/%s.log)\n' "$name" "$logs" "$name"
  if "$@" >"$logs/$name.log" 2>&1; then
    tail -n 3 "$logs/$name.log"
  else
    local code=$?
    tail -n 40 "$logs/$name.log" >&2
    fail "$name failed (exit $code); full log: $logs/$name.log"
  fi
}

mkdir -p "$root/third_party"
if [ ! -d "$sdk" ]; then
  run sdk-clone git clone --depth 1 --branch v0.10.0 https://github.com/rexglue/rexglue-sdk.git "$sdk"
fi
[ "$(git -C "$sdk" rev-parse HEAD)" = "$sdk_commit" ] ||
  fail "SDK must be v0.10.0 ($sdk_commit); refusing to modify another revision"
run sdk-submodules git -C "$sdk" submodule update --init --recursive --depth 1 --jobs "$jobs"
run sdk-patches python3 "$root/scripts/apply_sdk_patches.py" "$sdk" \
  "$root/patches/rexglue-v0.10.0-mcla.patch" \
  "$root/patches/rexglue-minmax-blend-factor.patch" \
  "$root/patches/rexglue-local-install.patch" \
  "$root/patches/rexglue-macos-present-queries.patch" \
  "$root/patches/rexglue-vulkan-output-capture.patch" \
  "$root/patches/rexglue-vulkan-present-blit.patch" \
  "$root/patches/rexglue-vulkan-swapchain-capture.patch" \
  "$root/patches/rexglue-moltenvk-runtime-override.patch"
# Linux /proc and PS5 FFmpeg patches do not apply to the macOS runtime.
if [ "$mode" = prepare ]; then
  printf '\nSDK sources prepared. Next: ./scripts/make_macos.sh --sdk-only\n'
  exit 0
fi

run moltenvk-runtime python3 "$root/scripts/prepare_moltenvk.py" "$root/out/deps"
moltenvk_library="$root/out/deps/moltenvk-1.4.2/MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib"
cd "$sdk"
run sdk-configure cmake --preset mac-arm64 \
  -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_TRACY=OFF \
  -DREXGLUE_REGISTER_PACKAGE=OFF \
  -DREXGLUE_MOLTENVK_LIBRARY="$moltenvk_library" \
  -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" \
  -DCMAKE_OBJC_COMPILER="$cc" -DCMAKE_OBJCXX_COMPILER="$cxx" \
  -DCMAKE_OSX_SYSROOT="$sysroot" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.3
run sdk-build cmake --build out/build/mac-arm64 --config Release --parallel "$jobs"
run sdk-install cmake --install out/build/mac-arm64 --config Release
mkdir -p "$install/share/licenses"
cp "$root/config/licenses/MoltenVK-LICENSE" "$install/share/licenses/MoltenVK-LICENSE"
[ -x "$install/bin/rexglue" ] || fail 'SDK executable was not installed'
if [ "$mode" = sdk ]; then
  printf '\nSDK installed: %s\n' "$install"
  exit 0
fi

cd "$root"
if [ -n "$iso" ]; then
  run extract python3 scripts/extract_game.py "$iso" "$root/game"
fi
[ -f game/default.xex ] || fail 'game/default.xex is missing; run again with --iso "/path/to/your.iso"'
python3 -B -c 'import sys; sys.path.insert(0, "scripts"); from extract_game import xex_title_id, EXPECTED_TITLE_ID; title=xex_title_id("game/default.xex"); sys.exit(0 if title == EXPECTED_TITLE_ID else "Unsupported or invalid game/default.xex: expected title 545407F8")'
run codegen "$install/bin/rexglue" codegen mcla_manifest.toml
if [ "$native_metal" = auto ]; then
  if [ -f "$root/out/native-metal/prepared/mcla_metal_shader_info.h" ]; then native_metal=ON; else native_metal=OFF; fi
fi
run game-configure cmake --preset mac-arm64-release   -DMCLA_NATIVE_METAL="$native_metal" -DMCLA_METAL_SHADER_DIR="$root/out/native-metal/prepared" \
  -DCMAKE_PREFIX_PATH="$install" -DCMAKE_CXX_COMPILER="$cxx" \
  -DCMAKE_OSX_SYSROOT="$sysroot" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.3
run game-build cmake --build --preset mac-arm64-release --target mcla mcla_controller_check --parallel "$jobs"
mkdir -p "$root/out/build/mac-arm64-release/vulkan/licenses"
cp "$root/config/licenses/MoltenVK-LICENSE" "$root/out/build/mac-arm64-release/vulkan/licenses/MoltenVK-LICENSE"
launcher=play_macos.sh
if [ "$native_metal" = ON ]; then launcher=play_metal_macos.sh; fi
printf '\nBuild complete. Start with: ./scripts/%s\n' "$launcher"
if [ "$play" -eq 1 ]; then exec "$root/scripts/$launcher"; fi
