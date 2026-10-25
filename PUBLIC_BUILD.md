# mcla-macos: local builds and public releases

The public release is source-only. It is not a ready-to-play game download.
Use your own copy of **Midnight Club: Los Angeles Complete Edition (Xbox 360,
USA/Europe, title 545407F8)**. Game extraction, PowerPC recompilation and shader
capture/translation happen on your machine. No disc download is provided.

## Requirements

- Apple Silicon Mac and macOS 14 or later. Gameplay is currently verified on
  M4 Max; support for every Mac/model/display is not claimed.
- Xcode or compatible Apple C++23 Command Line Tools, Python 3, Git, CMake
  3.25+, Ninja. For example: `brew install cmake ninja python`.
- Space for your ISO, extracted game data and a local build.

## Bootstrap and capture your own shaders

Clone this repository, then build the Vulkan capture bootstrap from your ISO:

```sh
./scripts/make_macos.sh --vulkan --iso '/absolute/path/to/your.iso'
./scripts/play_macos.sh --mcla_native_capture="$PWD/out/native-metal/capture" \
  --mcla_native_capture_seconds=1800
```

Visit the menu, garage, paint/neon previews, races and driving scenes to collect
materials. The bootstrap uses MoltenVK and can have rendering limitations.
A newly visited material may require a further local capture. Do not upload
these captures. Close the game before reconfiguring the build.

Prepare the pinned, separately licensed shader translator reference:

```sh
git clone https://github.com/KoreanSeats1/MCLA-4iOS.git ../mcla-4ios
git -C ../mcla-4ios checkout 90eb2d9cf334cdef3aacc64aee035ed07ee65407
python3 tools/native_metal/build_tools.py --reference ../mcla-4ios
python3 tools/native_metal/prepare.py \
  --capture out/native-metal/capture \
  --output out/native-metal/prepared --reference ../mcla-4ios
./scripts/make_macos.sh --metal
./scripts/play_metal_macos.sh --mcla_metal_render_height=0 --mcla_fps=60
```

The tools validate capture boundaries and compile the resulting Metal programs.
A capture only covers materials actually encountered; the maintainer's 605
programs are not a downloadable requirement or included asset. Your own coverage
may differ. Capturing more scenes and preparing the accumulated capture again
can extend your local corpus.

## Package a private app

```sh
python3 scripts/package_macos.py --output '/absolute/path/MCLA Metal Beta.app'
```

The destination must not exist. Packaging includes your extracted game data,
generated executable and captured shaders. **Keep the resulting app private.**
The optional `--icon` must point to artwork you supply; no game cover is bundled
with the public source. Local ad-hoc signing is not Developer ID notarization.
User settings and saves are stored under `~/.local/share/mcla`.

## Public release boundary

Public Git and release archives contain the macOS host/renderer source, build
scripts, configuration, attribution and open-source notices. The generic
`generated/rexglue.cmake` SDK helper is included; generated guest functions are
not. Open-source components retain their original licenses and credits.

Exclude ISO/XEX/RPF/BIK files, keys, game textures/models/audio, game screenshots
and cover art, translated game shaders, capture logs, saves, generated guest
C++/headers, executables, shared libraries, app bundles, and any local Git history
that ever contained those files. The compiled game executable itself includes
translated game code; removing its data folder does not make it a public asset.

`scripts/export_public_source.py` exports a checked source snapshot and SHA-256
manifest into a **new directory**, without `.git` history. It rejects binary or
unexpected files and obvious credential markers. This is a technical content
check, not an assertion about every possible third-party right. Review
`CREDITS.md`, `LICENSE`, and retained component notices before distributing.
