# macOS Metal roadmap

## Beta 4: live resolution selection in the existing Display menu

Requested on 24 October 2026. Status: released as Beta 4, version 0.4.0, Build 7.

- Add a resolution selector alongside FPS Target, VSync and Fullscreen in the
  game's existing Display submenu, using the same controller navigation.
- Offer Native/Auto and supported lower resolutions appropriate to the active
  display. Show actual pixel dimensions and retain the selected aspect ratio.
- Apply changes during play without restarting the game. Keep camera projection,
  HUD proportions and menu backgrounds correct in windowed and fullscreen modes.
- Confirm the new mode with a countdown; restore the previous working mode if
  confirmation times out. Persist only confirmed settings across app launches.
- Handle display changes and unavailable saved modes with a working Auto fallback.

Implementation must distinguish internal render resolution from window/display
output resolution. The current renderer freezes scene dimensions at startup;
live switching therefore requires safe GPU synchronization and rebuilding or
invalidating all affected scene targets, resolves and cached texture bindings.
Changing only the menu value or CAMetalLayer size is insufficient.

Acceptance checks: switch repeatedly between Native and lower resolutions in
free roam, a race, the garage and the map/mission menus; verify image proportions,
complete rendering, controller navigation, timeout recovery and saved settings.

The test build adds Display Native, 16:9, 16:10, 21:9, 32:9 and 4:3 aspect
choices. The renderer resizes internal scene targets transactionally, updates
camera projection, and preserves paused backgrounds. Output stays at the active
display density; incompatible aspect ratios are fitted with black bars.
Only confirmed menu options are saved to the user configuration.

Validation so far: release build passed; display-mode math passed 48 combinations
of representative display sizes and aspects. Native-aspect live resolution
changes were exercised in game. The user confirmed native, 16:9, 21:9 and 32:9 vegetation and
timeout recovery. Logs confirm live transitions, confirmations and saving.
Explicit B cancellation remains a separate manual verification item. Physical external displays have not
been tested. Run the independent mode test with:

```sh
clang++ -std=c++20 -I . tests/metal_display_modes.cpp -o /tmp/mcla-display-modes
/tmp/mcla-display-modes
```

## Beta 5 quality options

- City and traffic detail distance choices extend through 6.0. These scale
  existing guest LOD hooks; they do not guarantee six times the visible range.
- Traffic removal-distance choices extend through 1,200 metres. This controls
  the removal threshold, not the vehicle spawn radius or traffic density.
- Display adds live OFF / FXAA antialiasing. The FXAA-style filter runs in the
  final presentation copy, after the game's HUD composition. It may soften HUD
  text; compare visually. Internal resolves and reflection/shadow textures are
  unaffected. This does not implement temporal AA or multisample targets.
- Live menus save through the existing user settings path. High LOD values remain optional experimental settings; saved user selections
  are preserved.
- Normal-launch sampling defaults: 16x anisotropic filter, material LOD correction -0.25,
  64 validation blocks per mip/layer, direct membership computation.
- 603 local captured shader programs compile without errors. These shader
  inputs remain local and are excluded from public source archives.
- User confirmed clearer distant buildings with depth of field disabled and
  improved distance detail at city LOD 1.5. Streaming pops remain unresolved.
- Shadow stability and reflection fidelity remain under investigation. No
  shadow-resolution, light-intensity or reflection-content fix is claimed.

Beta 5 packages the validated 603-program corpus matching its compiled metadata.
Normal app startup uses the tested sampling defaults without environment flags.
Diagnostic logs, GPU telemetry and surface tracing remain opt-in. The settings
menu owns persistence; private game content remains outside public source.

## SMAA: AA Test 1, promoted to Beta 6

The Display menu offers OFF, FXAA and SMAA HIGH. SMAA is a portable Metal 3.1
three-pass high-preset implementation derived from the canonical foundation
SPIR-V, with original Area/Search lookup textures and retained MIT notices.
The sources are embedded; no iOS metallib or external checkout is needed at
runtime. Modes are selected live and never stacked. Present copies use the
selected spatial filter; game render targets and resolves remain unchanged.
A dedicated bundle-selected metal-aa-test.toml profile starts from a copy of
the production settings and keeps later test selections separate.

GPU smoke validation covers pipeline linkage, completion without GPU errors,
constant color/alpha preservation, diagonal edge smoothing and orientation
at 96x64 and 64x96. The user confirmed SMAA works well in game, and runtime logs confirm live
mode switches without reported SMAA failures. No matched performance advantage
over FXAA is claimed. Temporal AA/MetalFX remains deferred until suitable depth,
motion vectors and camera jitter/history integration are available. No
spatial MetalFX option is included, as requested by the user.

Rebuild the canonical SMAA source with tools/native_metal/prepare_smaa.py;
see its --help for required source and SPIRV-Cross paths. GPU smoke test:

```sh
clang++ -std=c++20 -fobjc-arc -mmacosx-version-min=14.0 -I . \
  tests/metal_smaa_smoke.mm -framework Foundation -framework Metal \
  -o /tmp/mcla-smaa-smoke
/tmp/mcla-smaa-smoke
```

Beta 6 (0.6.0, Build 11) promotes the validated SMAA path to the installed app.
The release bundle uses metal-beta.toml; the selected AA mode is migrated from
the successful test profile while all other production settings are retained.
The test profile remains separate for future experiments. Existing Beta 5 and
its settings are backed up before replacement.

## Ray tracing and particle-color investigation after Beta 6

This is a separate diagnostic build, not a completed ray-traced vehicle effect.
The standalone tests/metal_raytracing_smoke.mm builds a real Metal acceleration
structure and verifies first hits, misses and a reflected second hit for 4,096
rays on the Apple M4 Max. Synthetic geometry dispatch timing is not a forecast
of game reflection performance. Actual scene transforms and material bindings
must be validated before constructing a garage scene for ray-traced reflections.

An opt-in MCLA_RT_GEOMETRY_AUDIT launch includes raw guest vertex/index payloads,
vertex declarations, vertex shader variant keys and VS constants in the existing
single-frame pixel-history probe. A shader filter can restrict the expanded
payloads. Existing per-buffer (2 MiB) and per-capture (64 MiB) limits apply.
These are raw guest snapshots, not validated world-space vertices. No diagnostic
is active in a normal production launch.

Full current-corpus shader validation: 603 Metal programs compile, 603 capture
program/ABI records pass auditing. audit_vertex_colors.py reports COLOR fetch
swizzles for all prepared vertex programs without modifying them. A passthrough
swizzle alone is not proof of a channel bug. The reported blue collision sparks
need an actual effect capture before making per-shader color corrections.

### Baseline reflection blending, 2026-10-24

The isolated Reflection Test build (0.6.2, build 13) implements Xenos source-alpha
factors for MIN/MAX in the handwritten Metal shader epilogue. The existing
ReXGlue translator patch does not cover this native path. All 603 shaders compile;
CPU state/reset checks and an actual Metal MAX-blend oracle pass.

The stationary garage capture had no applicable RGB MIN/MAX draws. At the reported
traffic light, two draws with PS key `623E2E2DAE9B9FF1` use SrcAlpha/MAX/One on a
512x256 target (`0x01660166`). A second complete capture confirms the live fix flag
on these draws. The user reports more natural reflections with the fix enabled.
The screenshots use different camera angles, so they cannot support a numerical
image-difference claim. No claim is made that all reflection defects are resolved.

Local captures: `pixel-history-1792865812432-f23040.json` (off) and
`pixel-history-1792865933203-f28410.json` (on), under Documents/mcla-pass-capture.
These private game-derived captures stay outside the source distribution.
The production app remains Beta 6; this correction is currently in the separate
test app, with its own settings profile and REFLECTION LIGHT FIX toggle.

Next: inspect the sharply bounded bright city blocks during the aerial loading
transition. The supplied screenshot establishes the visible symptom, not its
cause. Ray tracing remains deferred while baseline rendering is investigated.

### Aerial map lighting diagnosis, 2026-10-24

A bounded ten-frame capture series reproduces the sharply bounded bright city
blocks in the GPS map, not only in the loading transition. Material PS source
15953A3E036B16DB (ABI key 725E30359EABC088) samples a produced slot-13 collector's
green channel and multiplies direct sun by twice that value. A targeted input
capture (token 1792866947651, frame 35130) shows the matching polygon with green
128/255 inside and 8/255 outside. Thus the mask supplies nearly sixteen times
less direct sun outside the polygon. The artifact is upstream of presentation.

This establishes the immediate cause in the lighting input; it does not yet
establish why the collector contains that limited region or what the original
console renders. A probe-only neutral collector override can now select one
explicit observed PS source through the existing request shader field. It is
available only with diagnostics and MCLA_METAL_RENDER_PROBE, never enabled by
ordinary production settings. Use it for a reversible causal comparison before
choosing any permanent map-lighting correction. The private images and captures
remain local and are excluded from distribution.

A scoped neutral-collector A/B on the stationary map removes the bright polygon
and illuminates the city consistently (token 1792867457185, 93513 diagnostic
overrides). Baseline was restored afterwards. The probe now accepts either an
ABI variant key or a source hash; the first attempted source-only selection
performed zero overrides and is not used as evidence.

Experimental AERIAL LIGHTING FIX is separate from the diagnostic override and
remains disabled by default. It substitutes neutral collector green 0.5 only for
source 15953A3E036B16DB, produced slot 13, camera height above 2048 and a near-
vertical view (absolute view-down component above 0.95). It retains authored
material, sun and ambient math but intentionally bypasses collector shadows in
this aerial material; this is a scoped workaround, not a repair of the collector
producer. Other city shaders/loading cameras are not yet verified. Exact scope
and invalid/normal camera exclusions pass tests/metal_aerial_lighting.cpp.
Texture-group reuse is bypassed and not populated for substituted draws, so a
neutral heap cannot leak into another material sharing the same texture mask.
Production Beta 6 remains unchanged pending in-game validation and a milestone.

### Vehicle paint under overhead lamps, 2026-10-24

The user reports no distinct ceiling-lamp highlight on paint across builds.
A live pause/free-drive comparison under the Selma Ave canopy was recorded.
The running diagnostic has both confirmed fixes enabled; no paint-intensity
change has been applied. Captures 1792868475746 and 1792868553963 identify
vehicle material PS 439B193A3F675533, ABI CE3AA36754B7167D; it reads produced
512x256 environment slot 0 and 64x32 filtered slot 1, plus source material
slots 2/3/4 and produced collector 13. Slot 0 includes surrounding geometry
and bright lamp-like contributions; it is not an empty/fallback texture.
Input capture 1792868622129 records RGB maxima about 1.336/1.227/1.045 in
slot 0, versus 0.279/0.274/0.243 in filtered slot 1. Material slot 3 is all
zero in the observed first draw; this alone does not establish an error
(it may be an inactive damage layer).

The base-mip-only diagnostic (1792868851010) produced no clear improvement
on paint in the stationary frontal view. Traffic and lamps can vary between
screenshots, so no quantitative before/after claim is made. Baseline was
restored afterwards. The source shader includes Fresnel, material-weighting
and reflected-direction calculations; the absence of a particular lamp
highlight is not yet traced to one of those operations. The earlier MIN/MAX
fix corrects light accumulation only, and does not establish paint correctness.
Continue with material/vertex-interpolator and reflected-direction verification;
do not globally raise reflection brightness or invent a lamp highlight.

### Launch-only paint shader views

The next Paint Shader Test instruments only the observed source
439B193A3F675533 when both MCLA_METAL_RENDER_PROBE and MCLA_METAL_PAINT_PROBE
are explicitly enabled with diagnostics. Ordinary apps continue to compile the
unmodified shader. A live local probe request chooses paint_mode 0 (normal),
1 (sampled environment slot 0), 2 (filtered environment slot 1), 3 (initial
Fresnel factor), 4 (normalized material input normal), or 5 (slot-0 sample UV).
The diagnostic captures values before those registers are reused; it leaves
the material alpha and existing output scaling in place. It applies only to observed large scene targets (width >512, height >256);
small vehicle reflection targets retain normal shading to avoid feedback into
the environment map. This target limit is intentional for this local diagnostic,
not a general scene classifier. It is a diagnostic view, not a reflection correction.

Modes use reserved upper bits of RT0's appended blend word; existing lower
MIN/MAX flags and the 1072-byte ABI are preserved. Baseline requests reset the
mode to zero. Unknown mode values/materials and non-diagnostic launches produce
zero mode bits. Source-shape checks refuse changed instructions; idempotence and
scope tests pass. The instrumented shader compiles on the M4 Max Metal compiler.
Private source/texture captures and screenshots remain excluded from publishing.

Paint views captured in-game: mode 1 displays recognizable sharp overhead
fixtures/environment on the vehicle, while mode 2 displays a much smoother
appearance. Their stationary angled pause views are saved locally as
paint-view-1.jpg and paint-view-2.jpg. The earlier normal view uses another
camera angle and is not a valid pixel-difference reference. During the first
factor/normal sequence the user drove; those moving images are excluded from
comparative conclusions.

A second paused sequence records paint-still-fresnel.jpg (mode 3) and
paint-still-normals.jpg (mode 4) at the same angled view. The factor is visibly
nonzero and normals show distinct face directions. Display exposure and host
output scaling apply to these diagnostic colors, so the screenshots do not
establish exact normal magnitudes or numeric Fresnel values. No blanket normal
or reflection-direction correction is supported by these views. Baseline mode
zero was restored after the sequence; both previously validated fixes remain on.
Remaining investigation: vertex COLOR1 controls and the final material blend,
including sharp versus filtered environment weighting; no new paint correction
has been claimed or shipped.

## Beta 7 milestone — 0.7.0, Build 17

Promotes the in-game validated source-alpha MIN/MAX correction and scoped aerial
lighting fallback. Both are enabled by default; their DISPLAY toggles have been
removed at the user's request. Existing production settings are retained.
Launch-only paint views are inactive in ordinary launches and no paint correction
or ray-tracing feature is claimed. The aerial change remains a scoped collector
fallback (see diagnosis above), not a general repair of all shadow producers.
The user confirmed more natural reflected traffic lights and improved aerial
lighting without the bright island, with normal driving also improved.

Validation: 603 prepared shaders previously passed Metal compilation; the
production host rebuild passes. CPU MIN/MAX decoding/reset and real Metal GPU
blend oracle pass; aerial scope exclusions pass. Source credits retain the
upstream v1.0.1 reflection-blending provenance. Private game assets and captured
shader sources remain excluded from the public source export. Installed Beta 6
and its settings are backed up before replacing the production app.

After Beta 7, paint-weight diagnostics add modes 6 (zero sampled sharp environment
before the original material equations), 7 (zero filtered environment), 8
(vertex COLOR1), 9 (the scalar weighting the late sharp-environment blend),
and 10 (vertex COLOR0). The normal shader equations remain otherwise intact;
zeroing an input is an exclusion experiment, not a proposed production fix.
Mode words remain launch/material/large-target gated. A matching paint draw's
pixel-history metadata now includes VS float constants and packed boolean words,
so zero material values can be distinguished from missing source textures.
These extensions compile on the M4 Max and pass the instrumentation/scope tests.
They are confined to the separate Paint Weight Test app; installed Beta 7 and
its tag remain unchanged.

Paint-weight test, stationary paused views: baseline capture 1792871914148 and
late-weight capture 1792872134364. Body draw 824 uses source 439B193A3F675533.
The observed late sharp-blend scalar is 0.9287109375 in a target with output
exponent +4 (color info 0x430400), hence about 0.0580444 before output scaling.
This is one scalar in a larger nonlinear material equation, not a total
reflection percentage. Input Fresnel parameters include 0.07 and 0.625, not
zero. The user identifies the selected paint as Metallic. The paused mode-6
image changes paint subtly, while excluding the filtered environment (mode 7)
produces a clearer change; images contain time-varying traffic/light sources,
so these are qualitative comparisons, not isolated pixel error measurements.

A suspected unwritten TEXCOORD4.w was rejected on exact source inspection:
this VS exports TEXCOORD4.xyzw explicitly, with w originating in packed vertex
material data. Packed colors are word-byte-swapped before host attribute fetch;
raw BE payload bytes must not be interpreted directly as host RGBA.
Mode 8 shows COLOR1=(0,0,1) on the observed paint, but this also carries title
lighting/branch controls and does not alone establish a broken reflection mask.
No production paint correction has been made. Baseline mode was restored.
A reference material/finish comparison is needed before labeling the existing
low-contrast appearance a translation bug or altering authored reflectance.

### Neon preview missing shader, 2026-10-25

The user reports matte Metallic/Pearlescent finishes across vehicles plus absent
colored underbody illumination. The first capture of the garage neon preview
records a missing PS variant EF11AD94D83CBBB9, source EC62E63D9A9C539A, paired
with known VS FE6E6910A1BF8C56. Its code reconstructs positions from a sampled
texture, evaluates multiple distance falloffs, and writes RGB from light
constants including c64, making it a concrete candidate for the absent local
light contribution. This association still needs the visual comparison.

The captured pair passes metadata audit and both shaders compile on the M4 Max.
The known VS matches the existing source and metadata byte-for-byte. The new
PS alone is added to an otherwise unchanged corpus: prepared-024-neon contains
604 programs. Host rebuild succeeds with the matching generated metadata header.
Neon Shader Test 0.7.2/build 19 packages this corpus with the confirmed Beta 7
fixes enabled. Production Beta 7 is unchanged; no new finish/paint fix is claimed.

Earlier missing variants 565AB7B56FC2A802, 6A3BB8B6F0B3B02F and
8BFB245F5AA685C1 have not yet been captured or attributed. The new shader does
not resolve those three omissions. Captures and generated shaders stay private.

Neon validation: token 1792918978134 confirms five EC62E63D9A9C539A draws and
zero missing shader variants in that preview. A stationary blue selection has
c64 RGB approximately (0.00784,0.01176,0.05392). Floor-point history token
1792919123908 records direct changes from this shader, including HDR RGB
(3.0762,2.4883,1.6611) before to (3.4023,2.8906,3.0586) after two light draws.
Thus the added shader produces colored illumination, not merely geometry.
The screenshot shows a pale violet/blue pool under strong garage lighting;
exact original saturation is not established. No saturation multiplier added.

The user prioritizes matte Metallic/Pearlescent paint. Paint Coat Test 0.7.3,
build 20 retains all 604 programs and adds launch-only experimental modes
11/12: add positive sharp-minus-filtered environment detail times the measured
initial Fresnel, at strengths 0.5/1.0. Original base color, alpha and lighting
remain intact, but this is an explicit material enhancement, not a verified
restoration of the original console shader. It may add energy and needs visual
checks for excessive chrome-like appearance or clipped highlights. It is
unavailable in ordinary production launches and is not installed as a fix.
The instrumented shader compiles on M4 Max and scope/mode tests pass.

### Additional paint-shop shader coverage, 2026-10-25

Opening PAINT SHOP with the RX-7, paint type METALLIC, records another missing
PS variant 0545CBA6B669FAA8 (source 583853EBD5175F5F), paired with known VS
8791E62268D370D3 (source 795893B4376B7F66). This is distinct from the instrumented
439B193A3F675533 vehicle material. It includes normal-map reconstruction and a
view/light-direction-dependent specular term; the owning object/material has
not yet been identified, so it is not claimed to explain matte paint.

Capture-026-coat-materials metadata audit and compilation of the pair pass.
The VS is byte/metadata-identical to the existing program; only the new PS is
added to prepared-028-paint, now 605 programs. Matching host metadata rebuild
passes. Paint Complete Test 0.7.4/build 21 starts in original material mode
zero to compare completed coverage before enabling optional clearcoat detail.
The original versus mode-11 screenshots show clearer hood highlights with
mode 11, but window framing changed and no quantitative A/B claim is made.
The experimental coat has not been installed or labeled a console-correct fix.
Production Beta 7 remains unchanged; generated shaders/captures remain private.


### Beta 8 production milestone, 2026-10-25

The user approved clearcoat mode 12 (strength 1.0) after the stationary 605-program
Metallic comparison. A separate production-only source transform now retains
only sharp/soft environment samples and the original Fresnel weight. Ordinary
launches select the enhancement for this exact observed vehicle shader above
512x256, leaving reflection-map passes unchanged. Probe launches retain their
original A/B controls. No debug colors or environment flags are needed in release.
The enhancement is not claimed to restore console-correct paint, and other
finishes/scenes remain to be validated. There is no new menu toggle.

Beta 8 (0.8.0/build 22) includes 605 locally prepared programs, including neon
and additional paint-shop coverage. CPU gating/atomic-refusal/idempotence tests,
actual production shader compilation on M4 Max, and host rebuild passed.
Beta 7 app/settings were backed up before installing Beta 8 in Applications
and outputs. A normal bundle launch succeeds. Public source is exported into
a new Git history without screenshots, assets, generated game code or shader
captures. GitHub target: kiMb4LL/mcla-macos; publication status recorded separately.
