# mcla-macos

Native Apple Silicon / macOS Metal port of **Midnight Club: Los Angeles Complete Edition**, based on [holdmysocks/mcla-recomp](https://github.com/holdmysocks/mcla-recomp).

Current milestone: **Beta 8 — 0.8.0, Build 22**. [Releases](https://github.com/kiMb4LL/mcla-macos/releases) contain source and build tooling only. Supply your own game copy and capture/compile its shaders locally. No ready-to-play app, game data, keys, or generated game executable is distributed.

## Requirements

- An Apple Silicon Mac with **macOS 14 or later**. Gameplay is currently verified on **M4 Max**; other Mac models and external monitors are not yet verified.
- Xcode or compatible Apple Command Line Tools with C++23 support.
- Git, Python 3, CMake 3.25 or later, and Ninja.
- Your own **Midnight Club: Los Angeles Complete Edition, USA/Europe, Xbox 360 ISO**, title ID `545407F8`. Other game revisions are not supported without further work.
- Space for the ISO, extracted files, dependencies, and build output.

With Homebrew, install the build tools:

```sh
brew install cmake ninja python
```

## Build on macOS

Clone the project and check your tools:

```sh
git clone https://github.com/kiMb4LL/mcla-macos.git
cd mcla-macos
./scripts/make_macos.sh --check
```

Follow [PUBLIC_BUILD.md](PUBLIC_BUILD.md) for the complete sequence: extract your ISO, build the capture bootstrap, collect your own shader variants, prepare them with the pinned translator, and build the native Metal renderer.

The initial capture bootstrap uses Vulkan through MoltenVK on macOS. Once your local shader corpus is prepared under `out/native-metal/prepared`, build and launch the native Metal version:

```sh
./scripts/make_macos.sh --metal
./scripts/play_metal_macos.sh --mcla_metal_render_height=0 --mcla_fps=60
```

The native Metal gameplay path does not use Vulkan or MoltenVK. The first build downloads dependencies and can take time. Builds are incremental; after a failure, check `out/logs/` and run the same command again. Use `--jobs 6` to change the default build concurrency.

Game extraction, PowerPC-to-C++ recompilation, and shader translation happen locally. The public source does not include the maintainer's captured shader corpus. Only materials you have visited will be captured; unvisited materials may require another capture and preparation pass.

## Create your private macOS app

After building the native Metal executable and preparing your local shaders:

```sh
python3 scripts/package_macos.py --output '/absolute/path/MCLA Metal Beta.app'
```

The destination must not already exist. The packager copies your game data, shaders, runtime and licenses, then signs and verifies the ARM64 app locally. This is ad-hoc signing, not Developer ID notarization. An optional `--icon` uses artwork you supply yourself.

**Keep the resulting app private:** it contains game data and an executable generated from your game copy. It is not a GitHub release artifact.

Saves and app settings remain outside the bundle:

- Settings: `~/.local/share/mcla/metal-beta.toml`
- Logs: `~/.local/share/mcla/logs/metal-beta.log`
- Saves: the existing `~/.local/share/mcla` namespace

## Controller and graphics options

Pair an Xbox One Bluetooth controller in macOS Bluetooth settings before playing. The launcher selects SDL and the included SDL_GameControllerDB mapping. No additional controller kernel driver is required.

The in-game DISPLAY menu provides resolution and aspect-ratio selection, frame-rate target, fullscreen, VSync, motion blur, depth of field, and OFF / FXAA / SMAA High antialiasing. Supported aspect choices include Display Native, 16:9, 16:10, 21:9, 32:9 and 4:3. Confirm a resolution/aspect preview with A; B cancels, and a 15-second timeout restores the last confirmed mode.

PERFORMANCE provides city/traffic detail scales through 6.0 and traffic retention distance through 1,200 m. Larger values can increase load; a detail multiplier is not a guarantee of proportional visible range. Frame-rate targets are not performance guarantees.

## Beta 8 changes and limitations

- Clearcoat detail enhancement at strength **1.0** is active for the observed vehicle material. It adds sharp environment detail weighted by the existing Fresnel factor, excluding small reflection-map renders. This is a user-approved material enhancement, not a proven correction of the original console shader. Not all paint finishes and scenes have been validated.
- Local preparation supports the previously missing colored-neon light and an additional paint-shop specular shader. The private maintainer build has 605 programs; those game-derived shaders are not distributed.
- Reflected-light MIN/MAX source-alpha and scoped aerial-city lighting fixes remain enabled by default, without extra menu toggles.
- Earlier HUD, garage, checkpoint-smoke, foliage and fullscreen-menu corrections are retained.
- Shader coverage, texture streaming pops, shadow stability and reflection fidelity remain areas for further testing. Initial shader compilation can cause hitches.
- Ray tracing and temporal TAA/MetalFX are not implemented.

See [the roadmap](docs/ROADMAP.md) for technical history. For an error such as `Call to invalid or unregistered function at guest address ...`, report that address and the relevant log excerpt in an issue. Keep captures, game-derived shader dumps, saves and private data out of public issue attachments.

## Credits and license

See [CREDITS.md](CREDITS.md) and [native Metal provenance](src/native_metal/UPSTREAM.txt) for incorporated code, pinned revisions and retained component licenses. Core foundations include holdmysocks/mcla-recomp, MCLA-4iOS, LARecomp, ReXGlue/Xenia, XenonRecomp/XenosRecomp, SDL and SMAA.

GPL-3.0-or-later; see [LICENSE](LICENSE). Components retain their respective notices. *Midnight Club* is a trademark of Take-Two Interactive. This project is not affiliated with or endorsed by Rockstar Games or Take-Two.
