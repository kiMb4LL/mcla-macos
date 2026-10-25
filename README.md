# mcla-macos

Native Apple Silicon / macOS Metal port of **Midnight Club: Los Angeles Complete Edition**, based on [holdmysocks/mcla-recomp](https://github.com/holdmysocks/mcla-recomp). Project repository: [kiMb4LL/mcla-macos](https://github.com/kiMb4LL/mcla-macos). See [CREDITS.md](CREDITS.md) for incorporated projects and licenses.

Current milestone: **Beta 8 — 0.8.0, Build 22**. Public releases contain source and build tooling only. Build your private app locally using your own game copy and locally captured shaders; no ready-to-play app or game-derived executable is distributed.

Static recompilation of *Midnight Club: Los Angeles Complete Edition* (Xbox 360, title 545407F8) to native code, for Windows, Linux and jailbroken PS5 consoles.



**This repository contains no game code, assets or keys.** You supply your own legally obtained copy; a script extracts what is needed on your machine, and the recompiled code is generated locally and never committed. What you build is for you, not for sharing.

## Status

| Target | State |
|---|---|
| macOS Apple Silicon, native Metal | Tested on M4 Max: gameplay, garage, Xbox controller, SMAA, live resolution/aspect selection including ultrawide. Other Macs are not yet verified. |
| Windows, Direct3D 12 | Plays: career, races, garage and upgrades, with audio and a controller, at 30 FPS by default. |
| Windows, Vulkan | Reaches the title screen; not tested further. |
| Linux, Vulkan | Builds and plays natively: free roam holds 30 FPS on an Intel Core Ultra 5 238V laptop (Mesa ANV). Tested by one user. |
| PS5 (jailbroken) | Plays at a steady 30 FPS on a PS5 Pro (firmware 13.42); the zoomed-out map runs at 20 to 25. Also installed from scratch and played on a PS5 Slim (firmware 12.70). |

Car reflections are fixed on every renderer (cars no longer come out white with a glow at night):


## Which release of the game

Only **Midnight Club: Los Angeles Complete Edition, USA/Europe, for Xbox 360** (title id `545407F8`), as a disc image (`.iso`). The fixes in `config/` are addresses in that release's executable; another region or revision would need them checked again.

## How it works

The game's PowerPC code is translated to C++ ahead of time by the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) (BSD-3, derived from Xenia), which also provides the Xbox 360 kernel, GPU and audio reimplementation. This repository holds the project manifest, function hints, a small host application, patches to the SDK and the build scripts.

## Windows

You need Windows 10 or 11 (x86-64) with a Direct3D 12 graphics card, and about 20 GB of disk. In PowerShell:

```powershell
git clone https://github.com/holdmysocks/mcla-recomp.git
cd mcla-recomp
.\scripts\make_pc.ps1 -Iso C:\path\to\your.iso
```

The script checks for Git, CMake, Ninja, Python 3, Visual Studio Build Tools 2022 (C++ workload) and the project's own Clang 20, and offers to install what is missing (answer `y`, or add `-InstallTools`); the Build Tools ask for administrator rights. It then clones and patches the ReXGlue SDK v0.10.0, builds it (the long step, once), extracts your game into `game\`, recompiles it and builds `out\build\win-amd64-release\mcla.exe`. Each step is skipped when its result is already there, so after a failure or an update you run the same command again. Logs are in `out\logs`.

**Play:** double-click the **Midnight Club Los Angeles** shortcut the build leaves in the repository folder, or `mcla.exe` itself. Keep the folder where it was built; the game data is read from `game\`. An Xbox or PlayStation controller works.

Options go after the program name, for example `mcla.exe --fullscreen=true --mcla_fps=60` (30, 60, 120, or 0 for uncapped). The pause menu has three extra entries: DISPLAY (frame-rate target, vsync, fullscreen, motion blur, depth of field), PERFORMANCE (detail options) and CONTROLS (button prompts, intro speed); changes are saved to `mcla.toml` next to `mcla.exe`.

**Update:** `git pull`, then `.\scripts\make_pc.ps1` again.

| If | Then |
|---|---|
| The SDK build fails with `'crtversion.h' file not found` | Another Clang on your path was used. Update and run `make_pc.ps1` again: it now uses only its own. |
| Step 1 fails after downloading Clang, with `unable to run program "xz -d -qq"` | Windows 10's `tar.exe` cannot unpack `.tar.xz`. Update and run `make_pc.ps1` again: it now unpacks the archive with Python when `tar.exe` cannot. |
| `codegen failed` | `game\default.xex` is missing or not the supported release; see the end of `out\codegen.log`. |
| The game closes by itself | Start it with `--log_file=run.log --log_level=info` and open an issue with the end of that file. |

## Linux

Tested on Ubuntu 26.04. You need Clang 20 and LLD (`clang-20`, `clang++-20`, `lld-20`), CMake 3.25+, Ninja, Python 3, Git, a Vulkan 1.3 driver, and these packages (Debian/Ubuntu names): `libgtk-3-dev libx11-xcb-dev libxss-dev libvulkan-dev libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev libdecor-0-dev libasound2-dev libpulse-dev libpipewire-0.3-dev`. Linux 6.11 or newer is recommended.

```bash
git clone https://github.com/holdmysocks/mcla-recomp.git
cd mcla-recomp
git clone --recursive --branch v0.10.0 https://github.com/rexglue/rexglue-sdk.git third_party/rexglue-sdk
cd third_party/rexglue-sdk
git apply ../../patches/rexglue-v0.10.0-mcla.patch
git apply ../../patches/rexglue-minmax-blend-factor.patch
git -C thirdparty/FFmpeg apply ../../../../patches/rexglue-ffmpeg-ps5-config.patch
git apply ../../patches/rexglue-linux-procmap-query.patch
git apply ../../patches/rexglue-linux-wait-sleep.patch
CC=clang-20 CXX=clang++-20 cmake --preset linux-amd64 -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_TRACY=OFF
cmake --build out/build/linux-amd64 --config Release
cmake --install out/build/linux-amd64 --config Release
cd ../..
python3 scripts/extract_game.py /path/to/your.iso
SDK=$PWD/third_party/rexglue-sdk/out/install/linux-amd64
"$SDK/bin/rexglue" codegen mcla_manifest.toml
CC=clang-20 CXX=clang++-20 cmake --preset linux-amd64-release -DCMAKE_PREFIX_PATH="$SDK"
cmake --build --preset linux-amd64-release
./scripts/play_linux.sh
```

On Wayland, put `vulkan_allow_present_mode_immediate = false` and `vulkan_allow_present_mode_mailbox = false` in `out/build/linux-amd64-release/mcla.toml`; without them the game presents about 1,000 times a second and keeps the GPU busy.

## macOS (Apple Silicon, experimental)

The first Apple Silicon beta uses a title-native Metal renderer; see the
native Metal section below for build and packaging instructions. The following
setup also retains the existing Vulkan backend through official MoltenVK 1.4.2,
pinned by archive and library SHA-256, as an explicit fallback.

You need Git, CMake 3.25+, Ninja, Python 3, and current Xcode or Command Line
Tools with C++23 and macOS Metal frameworks. With Homebrew, install the build
tools using `brew install cmake ninja python`. The SDK builds and stages its
own Vulkan loader and stages MoltenVK 1.4.2; a separate Vulkan SDK is not needed.

```sh
./scripts/make_macos.sh --check
./scripts/make_macos.sh --iso "/path/to/your.iso"
./scripts/play_macos.sh
```

Only the Xbox 360 Complete Edition described above is supported. The ISO is
read without modification; extracted data goes into the ignored `game/`
folder. The build script verifies ReXGlue v0.10.0, initializes its pinned
submodules, applies the common MCLA and reflection fixes, builds/installs the
SDK, extracts the game, runs code generation, and builds `mac-arm64-release`.
Linux-specific and PS5-only patches are omitted. `prepare_moltenvk.py` downloads
the official Khronos macOS release into `out/deps`, verifies both SHA-256 values,
and extracts only the dylib and license. The SDK's optional runtime override
keeps the same library installed and staged by later builds. SpeedBreaker is
not required. MoltenVK 1.4.1 produced uniform-color swapchain images after a
resize on the tested M4 Max; 1.4.2 produces full title-screen images with the
normal presenter. Its [release notes](https://github.com/KhronosGroup/MoltenVK/releases/tag/v1.4.2)
include a fix for 1x1 swapchain drawables after recreation. The precise upstream
change responsible for this local failure has not been isolated.

The local-install patch makes CMake user package registration optional. This
script disables registration and passes the SDK prefix explicitly, keeping
the installation inside the project directory.

The macOS presentation patch waits for the presentation queue before retiring
a swapchain on resize. On MoltenVK, it also uses the existing guest occlusion
sample-count fallback instead of the host query path, whose render-pass
lifetime currently fails Vulkan validation. The fallback may increase overdraw.

The first build downloads dependencies and takes time. It uses four concurrent
jobs by default; change this with `--jobs 6`. Run the same command again after
a failure: patches are checked before application, extraction skips complete
files, and Ninja builds incrementally. Logs are in `out/logs/`.

To prepare the SDK sources without build tools, use `--prepare`. To build only
the SDK, use `--sdk-only`. Add `--play` to launch after a successful game build.
The launcher checks for the runtime libraries and selects the staged MoltenVK
driver. Game options pass through, for example:

```sh
./scripts/play_macos.sh --log_file=run.log --log_level=info
```

MoltenVK is now community-maintained. This port keeps the SDK's matching
revision for initial validation; switching to KosmicKrisp is a separate change.

### Xbox One Bluetooth controller

Pair the controller in macOS Bluetooth settings. The macOS launcher selects
SDL and loads `config/gamecontrollerdb.txt` using an absolute path. This is an
unmodified snapshot of SDL_GameControllerDB; its source commit and license are
in `config/licenses/`. SDL normalizes Xbox buttons, both sticks, triggers and
the D-pad to the existing Xbox 360 input implementation. Controller hotplug is
handled by the existing SDL driver; no extra kernel driver is installed.

The independent `mcla_controller_check` target checks detection, the selected
GUID/mapping and actual button/axis events. After building, run:

```sh
./out/build/mac-arm64-release/mcla_controller_check config/gamecontrollerdb.txt 20
```

### macOS performance

The launcher defaults `MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS` to `0`, while
respecting an explicit override. A macOS sample showed the graphics command
thread blocked on the shared Vulkan queue lock while the presenter waited for
a CAMetalLayer drawable. Asynchronous MoltenVK submission moves command
encoding out of that host-side lock. No world detail or shading options change.
To compare the original behavior, run:

```sh
MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS=1 ./scripts/play_macos.sh
```

The ARM64 guest fence-spin path also uses the CPU `yield` hint between its
existing periodic scheduler yields, following the same approach as
[MCLA-4iOS](https://github.com/KoreanSeats1/MCLA-4iOS/tree/90eb2d9cf334cdef3aacc64aee035ed07ee65407).
This is a lightweight processor hint, not a frame-rate unlock. Keep frame
capture, shader dumping, Vulkan validation and CSV logging off for ordinary
play. A 60 FPS target alone cannot fix a renderer exceeding its frame budget.

### Native Metal beta for Apple Silicon

Planned macOS features, including live resolution selection in the Display menu,
are tracked in [the macOS Metal roadmap](docs/ROADMAP.md).

Milestone **0.6.0 / Beta 6 (Build 11)** adds live SMAA High alongside OFF
and FXAA in Display. The canonical three-pass SMAA shaders compile from embedded
portable macOS Metal source, with the original Area/Search lookup textures and
MIT notices retained. Modes are mutually exclusive; normal resolves, shadow
maps and reflection targets are untouched. GPU smoke tests cover constant
color/alpha preservation, edge smoothing, orientation and two target sizes;
the user confirmed SMAA works well in game. Production settings retain their
normal user profile; isolated AA-test settings do not replace it wholesale.
Temporal AA/MetalFX remains unimplemented and is not listed as an option.

Milestone **0.5.0 / Beta 5 (Build 9)** adds live OFF/FXAA presentation
antialiasing, city/traffic LOD choices through 6.0 and traffic removal distance
through 1,200 m. Material filtering defaults to trilinear 16x anisotropy, with
an additional mip bias of -0.25 and 64 bounded validation samples per mip/layer.
Texture-sample membership is computed directly rather than scanning all sample
positions per decoded block. The local shader corpus is now 603 programs.
The user reports clearer distant buildings with DOF off and improved city detail
at 1.5; streaming pops, shadow stability and reflection fidelity remain open.
High LOD factors are experimental scales, not a promise of proportional visible
range. Retention distance does not increase the traffic spawn radius.

Milestone **0.4.0 / Beta 4 (Build 7)** adds live Render Resolution and Aspect
Ratio choices to the existing Display menu: Display Native, 16:9, 16:10,
21:9, 32:9 and 4:3. Camera projection and scene targets change together;
confirmation keeps a mode, B cancels, and a 15-second timeout restores it.
Confirmed settings are saved outside the app. The user verified vegetation in
native, 16:9, 21:9 and 32:9 formats, and confirmed timeout recovery. Display-mode
math passed 48 representative combinations; physical external monitors remain
untested. Earlier foliage, HUD and fullscreen-menu corrections are retained.

Milestone **0.3.1 / Beta 3.1** fixes stretched foliage impostors. The three
verified foliage vertex programs pack numeric geometry into D3DCOLOR TEXCOORD
attributes, which retain their BGRA interpretation. Applying the HUD's RGBA
color correction to those values displaced a captured two-metre plant's upper
edge sideways by 6.34 m. The corrected interpretation reduces that offset to
0.069 m while preserving its height. Vegetation, cyan HUD and native fullscreen
were confirmed together in gameplay. The diagnostic pixel-history probe can
capture bounded original vertex payloads and VS constants for these programs;
this remains disabled in normal launches. Build 6 also retries fullscreen after
raising the visible window, before fixing scene dimensions, because Cocoa can
decline the SDK's initial request on a hidden/background window.

Milestone **0.3.0 / Beta 3** adds the physical display pixel density and native
fullscreen aspect, with camera projection correction and aspect-correct HUD/menu
widgets. Fullscreen background/fade quads cover the expanded scene, avoiding
stale driving pixels below the map and mission screens. Gameplay and both menu
screens were confirmed on the M4 Max at 3456x2168; macOS reserves the notch strip
of the 3456x2234 panel. The local corpus remains at 572 programs. Cyan HUD colors, the garage selection menu and race-checkpoint
smoke were confirmed in gameplay. Wheel colors, material/reflection fidelity and
lighting on vehicles/roads/headlights/taillights remain open verification items.
The reported permanent yellow light was subsequently identified by the user as
the selected paint color. No lighting or reflection completion is claimed for
this milestone. Normal launches keep diagnostics and framebuffer capture off.


The macOS title-native renderer is now functional. It adapts the pinned
MCLA-4iOS renderer to SDL/CAMetalLayer and the project's ReXGlue 0.10.0 ABI,
with locally captured shader variants and runtime Metal compilation. The GPU
path does not use Vulkan or MoltenVK. See `src/native_metal/UPSTREAM.txt` for
source attribution and retained licenses. The earlier Vulkan path remains an
explicit fallback; the instructions above describe that fallback.

With a locally prepared corpus under `out/native-metal/prepared`, build with
`./scripts/make_macos.sh --metal` and run:

```sh
./scripts/play_metal_macos.sh --mcla_metal_render_height=0 --mcla_fps=60 --mcla_intro=fast
```

Bundle launches enable native display aspect through the `MCLANativeDisplay`
Info.plist key. CLI builds opt in with `--mcla_metal_native_aspect=true`.
Height 0 selects physical panel density for the fullscreen drawable (including
macOS's reserved notch area). macOS scaled desktop backing pixels are not
mistaken for panel pixels. Explicit positive heights request that scene height.
The display's current mode is queried, not changed. The initial fullscreen
transition completes before scene dimensions and camera aspect are frozen.
When native aspect is disabled, height 0 fits a 16:9 scene into the desktop
backing-pixel resolution; `--mcla_metal_native_aspect=false` restores this mode. Restart after changing
resolution. The guest's logical 1280x720 viewport stays unchanged. Frame targets
are 30/60/120, or 0 for unpaced operation; these are targets, not guarantees.
The native path has been driven on an M4 Max at 4112x2313. The corpus is still
incomplete: unvisited materials can lack shaders, and initial compilation can
cause hitches. No shader corpus, game data, or generated guest code is included
in the source archive.

Packed vertex colors follow the guest fetch swizzle. In particular, the HUD's
`.zyxw` fetch must not receive an additional BGRA exchange from Metal. The
reference renderer's packed-color correction is enabled. Native aspect also
enables its audited fullscreen-quad classifier for backgrounds/fades; other
material and HUD relocation experiments remain disabled. `--mcla_metal_guest_vertex_colors=false` restores the old
mapping for diagnosis. The HUD color correction was verified in live gameplay.

Exact-content shader identity caching avoids repeated canonical hashing without
using pointer-only identity. Two background workers prewarm libraries; disable
with `--mcla_metal_prewarm=false` for comparison. Performance capture is opt-in:
set `MCLA_METAL_BENCHMARK` to an absolute output directory and optionally
`MCLA_METAL_BENCHMARK_SECONDS=180`, then use `tools/native_metal/analyze.py`.
Normal play does not enable CSV capture or framebuffer readback. Early captures
without metadata.json lack sufficient display-timestamp precision for jitter
statistics; the analyzer excludes those statistics.

To create a private self-contained beta from the local executable, prepared
shaders and extracted game:

```sh
python3 scripts/package_macos.py --output '/absolute/path/MCLA Metal Beta.app'
```

The packager refuses existing output paths, clones/copies the game assets,
stages the native runtime and licenses, fixes the library search path and
ad-hoc signs/verifies the bundle. It is an ARM64 build, locally signed rather
than Developer ID notarized. Bundle launches default to Metal, native resolution,
60 FPS, fast intro and Xbox/SDL input. Explicit command-line/config choices take
precedence. Saves remain in the existing `~/.local/share/mcla` namespace;
`metal-beta.toml` and `logs/metal-beta.log` live there too. The app can be moved
without depending on the build directory. Its private game assets are separate
from the redistributable source archive.

### Renderer diagnostics

For black-screen diagnosis, `--vulkan_capture_output=/absolute/directory` saves
up to five pairs of guest-output and final-swapchain PPM images after roughly
1, 5, 15, 30 and 60 seconds of painting. Comparing them isolates presentation
from game rendering. Swapchain capture checks transfer-source support, uses a
GPU-to-host barrier, waits for submission completion, and invalidates readback
memory. It requires an RGBA8/BGRA8 swapchain. Capturing is disabled by default
and briefly stalls rendering when enabled.

`--dump_shaders=/absolute/directory` also saves the actual translated SPIR-V
modules alongside the existing shader dumps. This helps distinguish valid
Vulkan command submission from incorrect shader/texture results. Captures and
game-derived shader dumps should remain local, outside the source archive.

The presentation pipeline now caches its swapchain format, preventing needless
pipeline destruction and recreation on every frame.

For a separate final-output test, restart with `--vulkan_present_blit=true`.
This optional diagnostic path checks transfer/format support and performs a
linear Vulkan blit after composition, bypassing presentation effects, overlays
and aspect-ratio fitting. It fills the window and is disabled by default.
The approach was compared with [SpeedBreaker's presenter](https://github.com/SpeedBreakerProject/speedbreaker/blob/86cfaa4a6b257db9c8ad30798d34f0734c6ccf08/runtime/video/presenter.cpp);
this patch is an independent implementation for ReXGlue's resource lifetime
and dispatch APIs. A successful build does not establish visible hardware output.

The ordered SDK patch helper reconstructs each supported patch-stack prefix
from the pinned SDK. This keeps repeated builds working when later patches
change earlier patches' context, while rejecting unexpected local edits.

## PS5

You need a jailbroken PS5 that runs homebrew, with an FTP server payload (port 2121 by default) and a homebrew mounter that shows folders under `/data/homebrew` on the home screen (ShadowMountPlus was used). The build runs on **Arch Linux as root**: on Windows, an Arch distribution under WSL2. Allow about 30 GB of disk, 16 GB of memory, and about 45 minutes the first time.

On Windows, in PowerShell as administrator:

```powershell
wsl --install --no-distribution
wsl --update
wsl --install -d archlinux
wsl -d archlinux -u root
```

Then, in that Linux shell (your Windows drives are under `/mnt`, so `C:\Games\mcla.iso` is `/mnt/c/Games/mcla.iso`):

```bash
pacman -Sy --noconfirm git
cd /root
git clone https://github.com/holdmysocks/mcla-recomp.git
cd mcla-recomp
bash ps5/make_ps5.sh --iso /mnt/c/path/to/your.iso --console 192.168.1.50
```

Use your console's address, and start the FTP payload first. Without `--console` it only builds and prints what to copy where. Keep the repository under `/root`, not `/mnt/c`. The script installs its packages, builds the PS5 toolchain and Vulkan driver ([mihawk-99/PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan)), patches and builds the SDK, extracts and recompiles your game, packages the title and uploads it. Each step is skipped when its result exists, so you run the same command again after a failure or an update (`git pull` first). Logs are in `/root/mcla/logs`.

After the upload, let the mounter pick up `/data/homebrew/PPSA99779`; "Midnight Club: Los Angeles" appears on the home screen. On the console, `/data/mcla/game` holds the game data, `/data/mcla/mcla.toml` the settings and `/data/mcla/mcla-play.log` the log of the last start.

**Your own tile and theme (optional).** No artwork or music ships here. `--tile IMAGE` takes any common image (for example the [official cover art](https://assets-prd.ignimgs.com/2022/04/17/midnightcomplete-1650239367276.jpg)); `--theme FILE.at9` takes an ATRAC9 file. For a theme, turn the audio down first (`ffmpeg -i in.m4a -af loudnorm=I=-28:TP=-2 -ar 48000 -ac 2 quiet.wav`), then convert it with [AT9-AT3 Converter](https://github.com/BMK-Studio/AT9-AT3_Converter/releases) (AT9, PS4, bitrate 72). The console keeps a title's tile and sound from when it was first registered.

| If | Then |
|---|---|
| `this script needs Arch Linux` | Install Arch under WSL2 as above. |
| `SDK patch does not apply` | Remove `/root/mcla/rexglue-sdk` and run again. |
| `no FTP server at ...` | Start the FTP payload; check the address and `--ftp-port`. |
| A bar with frame rate and temperatures over the game | That is your homebrew enabler's overlay (with OnionHEN, `[overlay] enabled=false` in `/data/OnionHEN/config.ini`). |
| The game stops or closes | Fetch `/data/mcla/mcla-play.log` over FTP before starting it again and open an issue with it, your console model and firmware. |

If you hand this to an AI agent: it needs your disc image's path and the console's address from you, must not look for or download a disc image, and writes to the console only with `--console`.

## Missed functions

If the game stops with `Call to invalid or unregistered function at guest address ...`, the recompiler missed a function that is only reached through a pointer. Please open an issue with that line; the fix is one entry in `config/runtime_discovered.toml`.

## Credits

See [CREDITS.md](CREDITS.md) for macOS Metal components, pinned provenance and
license locations, including MCLA-4iOS.

- ReXGlue SDK by Tom Clay and contributors; Xenia by Ben Vanik and contributors.
- [LARecomp](https://github.com/mzzvxm/LARecomp) by mzzvxm and contributors, whose fixes several parts of this project are ported from, with permission.
- [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan) by mihawk-99 (GPL-3): the RADV port and toolchain the PS5 version is built on.
- XenonRecomp by hedge-dev, on which ReXGlue's analysis builds.
- The Linux build by [@MoonFuji](https://github.com/MoonFuji).

## Licence

GPL-3.0-or-later; see `LICENSE`. *Midnight Club* is a trademark of Take-Two Interactive. This project is not affiliated with or endorsed by Rockstar Games or Take-Two.

### macOS Metal Beta 7

Milestone **0.7.0 / Beta 7 (Build 17)** enables the validated MIN/MAX
source-alpha correction for reflected lights and the scoped aerial city-lighting
fallback by default. The DISPLAY menu has no switches for these correctness
fixes. The aerial fallback bypasses the limited collector only for the observed
city material with a high, near-vertical camera; ordinary driving shadows retain
the guest lighting path. Both changes were validated in-game. Vehicle paint
weighting remains under investigation; no new paint or ray-tracing fix is claimed.
Launch-only paint diagnostics remain inactive in ordinary app launches.


### macOS Metal Beta 8

Milestone **0.8.0 / Beta 8 (Build 22)** enables the user-approved clearcoat
detail enhancement at strength 1.0 for the observed vehicle material. It adds
positive sharp-versus-filtered environment detail weighted by the existing
Fresnel factor, preserving the original base calculation and alpha. Small
reflection-map renders are excluded to avoid feedback. This is a material
enhancement, not a proven repair of the original Xbox shader; all paint finishes
and scenes have not been validated. It is active on ordinary launches without
a menu toggle or diagnostic environment variables.

The private local build now has 605 shader programs, including the previously
missing colored-neon light and an additional paint-shop specular shader. The
shader corpus is game-derived and **is not included in this repository**.
Both Beta 7 lighting fixes remain enabled. Ray tracing and temporal MetalFX/TAA
remain unimplemented. See [PUBLIC_BUILD.md](PUBLIC_BUILD.md) for local build
steps and the exact distribution boundary.
