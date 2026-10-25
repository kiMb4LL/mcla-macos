# Credits and source provenance

This macOS port builds on holdmysocks/mcla-recomp and its contributors.
The project license is GPL-3.0-or-later; see LICENSE. Original copyright
notices and component licenses remain in their source files.

## Incorporated or adapted components

- **holdmysocks/mcla-recomp** — base project, game integration and recompilation configuration.
  https://github.com/holdmysocks/mcla-recomp
  Native Metal MIN/MAX source-alpha emulation follows the reflection-blending
  correction documented in upstream v1.0.1 and the bundled ReXGlue patch.
  https://github.com/holdmysocks/mcla-recomp/releases/tag/v1.0.1
- **KoreanSeats1/MCLA-4iOS and contributors** — native Metal renderer, native GPU
  services, capture structures, title hooks and camera patch, adapted for macOS.
  Pinned revision: 90eb2d9cf334cdef3aacc64aee035ed07ee65407. GPL-3.0;
  src/native_metal/renderer/LICENSE-MCLA-4iOS and src/native_metal/UPSTREAM.txt.
  https://github.com/KoreanSeats1/MCLA-4iOS
- **mzzvxm/LARecomp and contributors** — shader identity and game/menu fixes.
  Shader identity revision: 29daf87d5e891852486413103d97cf6207aaf787.
  Existing menu integration records its origin in src/settings_menu.cpp.
  GPL-3.0-or-later. https://github.com/mzzvxm/LARecomp
- **Theft4 foundation / ReXGlue / Xenia contributors** — graphics helper and
  texture conversion sources. Foundation revision:
  5ca8635b430749cd1b09029b3cb2aa4c731c8dcc. See per-file copyright notices
  and src/native_metal/renderer/LICENSE-ReXGlue (BSD-3-Clause).
- **ReXGlue SDK, Tom Clay and contributors; Xenia, Ben Vanik and contributors** —
  recompilation runtime, platform and input infrastructure. SDK source and
  third-party notices are kept in third_party/rexglue-sdk; the private app bundles
  their license files under Contents/Resources/Licenses.
- **hedge-dev and contributors** — XenonRecomp analysis foundation and
  XenosRecomp shader tooling. XenosRecomp MIT notice:
  tools/native_metal/LICENSE-XenosRecomp.md.
- **SDL and SDL_GameControllerDB contributors** — window, input and controller
  mappings. Mapping license: config/licenses/SDL_GameControllerDB-LICENSE.
- Existing upstream credits also include mihawk-99/PS5_Vulkan for the PS5
  platform and MoonFuji for the Linux build; see README.md.

## Engineering references

SpeedBreaker, Pinyon Shift, MetalRender, goldeneye-metal, Metal Fatigue and
Skate 3 recompilation projects were reviewed as references. Their review does
not imply incorporation of their source into this native Metal adapter.
Detailed incorporated-source paths and pinned revisions are recorded in
src/native_metal/UPSTREAM.txt.

## Distribution boundary

The locally installed app is a private bundle containing the user's extracted
game data. It is not the GitHub release artifact. Public source/release packages
must exclude the ISO, XEX, RPF archives, generated guest code, captured shaders,
saves and the private app bundle. Supply matching project source and retained
component notices with any distributable build. The cover icon is user-supplied
game artwork and is not included in the source archive.

## Local graphics additions

The optional presentation FXAA-style directional luminance filter is implemented
for this macOS port in MCLAMetalHelpers.h. It uses the FXAA approach associated
with Timothy Lottes/NVIDIA; no external FXAA shader source is bundled. It is
a spatial final-image filter, not temporal antialiasing or Metal MSAA.

The optional SMAA High path uses the original SMAA lookup textures and
canonical Theft4/MCLA-4iOS SMAA shaders, translated for macOS with SPIRV-Cross.
Credit: Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro and
Diego Gutierrez; MIT notice in src/native_metal/renderer/postfx/smaa/LICENSE.txt.
The app includes this notice as Licenses/SMAA-LICENSE.txt. The SMAA project is
https://github.com/iryoku/smaa. Host integration provenance and source digest
are recorded in src/native_metal/UPSTREAM.txt and MCLASmaaSources.h.


Beta 8's scoped clearcoat detail enhancement and production integration were
implemented for this macOS port. They build on the attributed MCLA-4iOS native
material adapter and the game's locally translated material; the generated game
shader itself is not redistributed. Additional neon and paint-shop shaders
are captured and compiled locally, and are not part of public source releases.
