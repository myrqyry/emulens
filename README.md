# emulens

GPU-accelerated lens, optical, camera, and film-emulation effects for OBS Studio.
Use emulens as a source filter to build everything from restrained optical
imperfections to deliberately stylized analog looks without leaving the OBS
graphics pipeline.

**Public preview — v0.5.0.** All 19 effects, including Cinema Diffusion, Diopter, Wet Lens and Phone Wet Lens, are in this snapshot. Linux has passed isolated OBS/OpenGL tests. Windows and macOS compile/package success does not yet establish that the plugin loads and renders correctly on those platforms. See [CHANGELOG.md](CHANGELOG.md) and [release testing boundaries](docs/RELEASE_CHECKLIST.md).

## Showcase

Actual OBS renders using shipped defaults and selected presets.

<table>
  <tr>
    <th>Original</th>
    <th>Vidicon</th>
    <th>Starburst</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/original.webp" alt="Original" width="300"></td>
    <td align="center"><img src="assets/showcase/vidicon.webp" alt="Vidicon" width="300"></td>
    <td align="center"><img src="assets/showcase/starburst.webp" alt="Starburst" width="300"></td>
  </tr>
  <tr>
    <th>Light Leak</th>
    <th>Handheld</th>
    <th>Bokeh</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/light-leak.webp" alt="Light Leak" width="300"></td>
    <td align="center"><img src="assets/showcase/handheld.webp" alt="Handheld" width="300"></td>
    <td align="center"><img src="assets/showcase/bokeh.webp" alt="Bokeh" width="300"></td>
  </tr>
  <tr>
    <th>Particles</th>
    <th>Orton Glow</th>
    <th>Film Grit</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/particles.webp" alt="Particles" width="300"></td>
    <td align="center"><img src="assets/showcase/orton.webp" alt="Orton Glow" width="300"></td>
    <td align="center"><img src="assets/showcase/film-grit.webp" alt="Film Grit" width="300"></td>
  </tr>
  <tr>
    <th>Mirage</th>
    <th>Center Spot</th>
    <th>Bloom</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/mirage.webp" alt="Mirage" width="300"></td>
    <td align="center"><img src="assets/showcase/center-spot.webp" alt="Center Spot" width="300"></td>
    <td align="center"><img src="assets/showcase/bloom.webp" alt="Bloom" width="300"></td>
  </tr>
  <tr>
    <th>Pinhole</th>
    <th>Polaroid</th>
    <th>Daguerreotype</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/pinhole.webp" alt="Pinhole" width="300"></td>
    <td align="center"><img src="assets/showcase/polaroid.webp" alt="Polaroid" width="300"></td>
    <td align="center"><img src="assets/showcase/daguerreotype.webp" alt="Daguerreotype" width="300"></td>
  </tr>
  <tr>
    <th>Technicolor 2-Strip</th>
    <th>Wet Lens</th>
    <th>Phone Wet Lens</th>
  </tr>
  <tr>
    <td align="center"><img src="assets/showcase/technicolor.webp" alt="Technicolor 2-Strip" width="300"></td>
    <td align="center"><img src="assets/showcase/wet-lens.webp" alt="Wet Lens" width="300"></td>
    <td align="center"><img src="assets/showcase/phone-wet-lens.webp" alt="Phone Wet Lens" width="300"></td>
  </tr>
</table>

## Features

- 19 real-time optical, camera and film effects with 72 presets.
- GPU-native rendering, including multipass bloom and time-dependent Vidicon trails.
- Clear starting points with per-effect controls; no external optical-overlay assets.
- Works with upstream OBS filters, including scaling and cropping.

## Verified GitHub Actions builds

All eight platform/SDK jobs passed at source checkpoint `5f85e9b` in the [verified Actions run](https://github.com/myrqyry/emuLens/actions/runs/45962931025) (OBS 32.2.0 and 33.0.3; Linux x86_64, Windows x64, macOS Intel and Apple Silicon). The run produced eight downloadable test packages. Choose the package matching your installed OBS and architecture; CI artifacts are not tagged releases and may expire.

The module name is `emulens`. Both the shared native workflow and OBS
32.1.0 baseline enforce a 57-test Linux native/GPU floor. The separate
baseline CI run for the same source checkpoint did not pass; see [baseline CI](https://github.com/myrqyry/emulens/actions/runs/45962930485)
and [shared CI](docs/SHARED_CI.md) for the distinct verification paths.
The [December 15 qualification checkpoint](docs/SHARED_CI.md#december-15-2026-qualification-checkpoint) records 57 passed native tests, one optional Python skip, and the prior hosted Windows atomic-support and baseline contract failures. The Windows correction requires hosted verification.
The primary runtime evidence remains isolated Linux OBS/OpenGL tests.
Windows/macOS native loading, optical parity, streaming frame times and HDR
remain separate acceptance gates.

**Compatibility:** OBS 32.1.0+ is required for the baseline, but
a module compiled against a newer SDK may not load in an older OBS installation.
Use the version-specific archive, not a renamed older module.

The shared workflow is pinned to [`d97fd3f`](https://github.com/myrqyry/obs-plugin-ci/commit/d97fd3ff0531454db589c60bdf1d83878304d43c). Its engine handles SDK provisioning, compilation, staged-payload verification and archive readback. The caller adapters under `.github/scripts/` define project-specific rendering gates, assets and source selection.

### Release candidates

Use **Audit release candidate** (`.github/workflows/release-audit.yml`) to verify the exact successful shared CI artifacts without publishing. **Prepare release draft** (`.github/workflows/release-draft.yml`) creates a draft pre-release only after explicit redistribution review. Native runtime and ABI verification remain separate.

## Installation

OBS should be closed while replacing the plugin binary. Restart OBS after an
install so the shared module and shader data are reloaded together.

### Cross-platform wrapper

On Linux and macOS:

```bash
./build.sh
```

`build.sh` dispatches to the native installer. In a Windows-like shell it
prints the PowerShell command to use instead of attempting a Unix install.

### Linux

```bash
./install_local.sh
```

Installs to:

```text
~/.config/obs-studio/plugins/emulens
```

The installer supports explicit libobs CMake discovery overrides:

```bash
OBS_CMAKE_DIR=/path/to/libobs/cmake ./install_local.sh
# or
libobs_DIR=/path/to/libobs/cmake ./install_local.sh
```

It stages the CMake install into a temporary prefix, then copies the real module
and data tree into the OBS user-plugin layout.

Verify a Linux user install with:

```bash
./verify_install.sh
```

The verification script checks the plugin directory, shared module, shader,
preset directory, and locale directory. For release candidates, verify the staged binary and accompanying resources **without installing over a running user's plugin**. CPack source packaging does not honor Git ignore; the [release checklist](docs/RELEASE_CHECKLIST.md) includes mandatory source-archive privacy checks.

### macOS

```bash
./install_local_macos.sh
```

Installs to:

```text
~/Library/Application Support/obs-studio/plugins/emulens
```

Choose a CMake configuration through `BUILD_TYPE`:

```bash
BUILD_TYPE=RelWithDebInfo ./install_local_macos.sh
```

When Homebrew OBS is present, the installer supplies its prefix to CMake
automatically. The installer defaults to `Release`; `BUILD_TYPE=RelWithDebInfo` is optional.

### Windows

Run from PowerShell:

```powershell
.\install_local.ps1
```

The installer defaults to `Release`. Supported values are `Debug`,
`Release`, `RelWithDebInfo`, and `MinSizeRel`:

```powershell
.\install_local.ps1 -BuildType RelWithDebInfo
```

The user plugin is installed under
`%APPDATA%\obs-studio\plugins\emulens`.

The installers choose the user-level paths shown above; a custom prefix
is not needed for a default install. On Linux, `install_local.sh`
builds into a disposable stage, validates the binary/effect/locale and
prepares a rollback-safe replacement. Windows and macOS installation
still needs runtime verification on those platforms. Restart OBS afterward.

## Usage

1. Add a video or image source to a scene.
2. Right-click the source → **Filters**.
3. Click **+** → **emulens**.
4. Choose an **Effect Mode**.
5. Start from a preset or tune the visible controls directly.

### Effects

| Effect | Current behavior | Presets (OBS menu names) |
|---|---|---|
| **Vidicon (Trails)** | Pickup-tube image persistence with temporal RGB lag, red-dominant retention, optional comet/smear artifacts, tube noise, scanlines, registration drift, halation, and hum | **Vidicon: Tube Camera**, Vidicon: Long Exposure, Vidicon: Clean Tube |
| **Starburst** | Diffraction stars from point/specular highlights; brighter highlights produce stronger and longer rays | **Starburst: Diffraction**, Starburst: Horizontal Streak, Starburst: Glint, Starburst: Cross Filter |
| **Film Burn / Leak** | Procedural edge-biased light leaks with color shifting, directional bias, streaking, complexity, and multiple blend modes | **Film Burn: Edge Leak**, Film Burn: Warm Edge, Film Burn: Gate Flash, Film Burn: Amber |
| **Handheld Camera** | Position/rotation drift, breathing, tremor, step bob, inertia, correction motion, and optional blur | **Handheld: Operator**, Handheld: Running, Handheld: Breathing, Handheld: Drift |
| **Bokeh / Tilt-Shift** | Shallow depth-of-field with configurable focus region, highlight response, and 3–8 sided aperture shapes | **Bokeh: Natural**, Bokeh: Center Focus, Bokeh: Soft Focus, Bokeh: Night Lights |
| **Particles** | Floating dust, snow, and motes with source influence, focus shaping, polygonal particles, chromatic separation, and size-aware energy | **Particles: Natural**, Particles: Dust, Particles: Prism Motes, Particles: Snow |
| **Orton Glow** | Soft-focus photographic glow with blur, contrast, brightness, saturation, highlight boost, and blend modes | **Orton: Soft Print**, Orton: Veil, Orton: Dream Print, Orton: Velvet |
| **Film Grit** | Film-stock dirt, scratches, grain, flashes, instability, tone controls, scratch types, blend modes and optional highlight-driven halation | **Grit: Fine Stock**, Grit: 1920s, Grit: Worn Print, Grit: Projector, Grit: Halation Stock |
| **Mirage** | Layered mirrored/kaleidoscopic image echoes; large radius values reflect at image bounds instead of dropping samples to black | **Mirage: Glass Echo**, Mirage: Kaleidoscope, Mirage: Double Vision, Mirage: Split |
| **Center Spot** | Clear center with an optical outer ring: Soft Diffusion, Diopter, or Radial Zoom | **Spot: Soft Spot**, Spot: Diopter, Spot: Diffusion, Spot: Radial Zoom |
| **Bloom / Glow** | Multi-level bright-pass bloom with optional fixed lens contamination that scatters, veils, glints, refracts, ghosts, and supports anamorphic response | **Bloom: Clean Highlights**, Bloom: Halation, Bloom: Dusty Lens, Bloom: Night Glass, Bloom: Coated Glass |
| **Pinhole** | Soft lensless-camera rendering with diffraction softness, natural `cos^4` vignette falloff, sepia, and grain | **Pinhole: Optical**, Pinhole: Classic, Pinhole: Album Print |
| **Polaroid** | Instant-film color response with softness, vignette, emulsion shift, development, grain, and bleed | **Polaroid: Fresh Pack**, Polaroid: Warm Pack, Polaroid: Expired Pack |
| **Daguerreotype** | Silver-plate contrast, grain, tint, vignette, and edge softness | **Daguerreotype: Balanced Plate**, Daguerreotype: Polished Plate, Daguerreotype: Tarnished Plate |
| **Technicolor 2-Strip** | Restricted red/cyan dye-transfer character with saturation, strip offset, and glow | **Technicolor: Balanced Two-Strip**, Technicolor: Two-Strip Print, Technicolor: Registration Slip |
| **Wet Lens** | Stationary water-bead refraction of captured live pixels, with light-gathering glints | **Clean Raindrops**, Night Window |
| **Phone Wet Lens** | Broad near-lens refraction regions, captured-light ribbons and veiling glare | **Wet Phone Camera**, Rain on Streetlights, Heavy Wet Optics |
| **Cinema Diffusion** | Separate detail softening and thresholded highlight scatter; five optical-inspired profiles including a fixed weave | **Diffusion: Pro-Mist**, Diffusion: Black Pro-Mist, Diffusion: Satin, Diffusion: Digital Diffusion, Diffusion: Black Net |
| **Diopter** | Movable, rotatable full/split/strip/letterbox glass mask with local defocus, magnification and chromatic fringe | **Diopter: Split Field**, Diopter: Full Field, Diopter: Strip, Diopter: Letterbox, Diopter: Rotated Split |

**Bold** preset names are the defaults. All names above match the OBS preset menu.

## Effect controls

See the [optical behavior and controls guide](docs/EFFECTS.md) for detailed
information on Vidicon persistence, Bloom, Center Spot, Starburst, Mirage,
Particles and water-on-lens effects.

To reproduce the animations, see [Capture an effect showcase](docs/SHOWCASE.md).

## Optional Synapse integrations

These integrations are opt-in. Missing, disabled, stale or invalid providers leave manual optical settings intact.

### Audio-reactive optics

Handheld, Starburst and Vidicon can respond to local HyperDSP Transient
telemetry. Select an audio input, filter, response band and reaction
strength in **Audio reaction**. See [audio-reactive optics](docs/EFFECTS.md#audio-reactive-optics).
Unavailable, stale or invalid telemetry is rejected before it can replace the caller snapshot. No HyperDSP installation is required for manual optics.

### Timeline-reactive optics

Handheld, Starburst and Vidicon also expose **Timeline reaction**.
Select audience energy or one of eight authored musical-intent signals
and set reaction strength (0–100%). No audio input is required. The
Timeline contribution adds to the existing HyperDSP response, capped
at full strength. Default Off, unavailable or stale data preserve
the manual/audio response. See [Timeline reaction](docs/EFFECTS.md#timeline-reaction).

### Beatmap artwork tint (Synapse)

Starburst, Light Leak and Bloom can borrow the cached palette from a
visible Rhythm Workshop key overlay. Enable the existing artwork panel
or adaptive artwork colors on that overlay, then select it by name in
the filter's **Beatmap artwork tint** group. Choose one of six palette
roles and adjust Tint strength from 0–100%. Starburst uses its existing
**Colorize Rays** control. The selected color blends with the main manual tint
in encoded sRGB, preserving manual alpha, saved settings, and all
other optical controls. Light Leak's separate color-shift endpoint
and Bloom's ghost color remain manual.

The optional source is bound by UUID, so renaming it does not break the
route. No separate sharing toggle, image analysis, download, or new
thread is required: the existing off-render control task samples the
producer. If the source is hidden, disabled, removed, its artwork is
unavailable, or its observation is stale, the original tint is used.
This contract applies to SDR sRGB rendering only.

The real-module isolated OBS test can be run with
`tests/verify-artwork-optics.sh <emulens.so> <jkps-overlay.so> <jkps-data> <jkps-test-dir>`.
It uses Rhythm Workshop's deterministic loopback artwork fixture.

## Building

### Prerequisites

- OBS Studio development headers (`32.1.0+`)
- CMake `3.28+`
- C17-compatible compiler
- Python 3 for contract tests
- Ninja for the shipped Ubuntu CMake preset
- Visual Studio 2022 for the shipped Windows x64 preset
- Xcode for the shipped macOS preset

### Direct CMake build

```bash
cmake -S . -B build
cmake --build build
```

For local installation, prefer the platform installer so the module/data layout
matches what OBS expects.

### CMake presets

The repository ships configure/build presets for the supported CI/development
targets:

```bash
# Linux
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64

# macOS
cmake --preset macos
cmake --build --preset macos

# Windows
cmake --preset windows-x64
cmake --build --preset windows-x64
```

CI variants are available as `ubuntu-ci-x86_64`, `macos-ci`, and
`windows-ci-x64`.

## Tests

The canonical local test entry point is:

```bash
./tests/run_tests.sh
```

It configures the standalone test project, builds it, runs CTest, and then runs
the optional OBS Python integration test when `obspython` is available.

Choose a different test build directory with:

```bash
EMULENS_TEST_BUILD_DIR=/tmp/emulens-tests ./tests/run_tests.sh
```

Equivalent manual commands are:

```bash
cmake -S . -B tests/build -DENABLE_TESTING=ON
cmake --build tests/build --parallel "$(nproc)"
ctest --test-dir tests/build/tests --output-on-failure
```

Focused Python contract tests can run without the OBS Python runtime, for
example:

```bash
python3 tests/test_shader_syntax.py
python3 tests/test_render_pipeline.py
python3 tests/test_gpu_resources.py
python3 tests/test_bloom_lens_effect.py
python3 tests/test_intended_effects_recovery.py
python3 tests/test_mirage_radius_bounds.py
python3 tests/test_vidicon_reference_model.py
```

The November 26 optical reconciliation passed 53 of 54 registered CTest entries on Linux, including real OBS/OpenGL Wet Lens, Phone Wet Lens and optical flare pixel tests. `PythonIntegrationTest` skipped because `obspython` was unavailable. Six isolated installer-safety tests also passed. This is not full GUI, streaming-performance, or cross-platform runtime qualification.

## Architecture

emulens uses a strategy-per-effect architecture.

- **Core rendering** (`src/lens-core.c`) — filter lifecycle, settings snapshots,
  shared GPU resources, render dispatch, dimensions, and final composite.
- **OBS helpers** (`src/obs-utils.c`) — upstream capture, common parameter
  binding, shader loading, render helpers, and settings rebinding.
- **Effect strategies** (`src/strategies/`) — one file per effect mode.
- **UI** (`src/lens-ui.c`) — dynamic OBS properties, mode visibility, preset
  selection, and control ranges.
- **Shaders** (`data/emulens.effect`) — effect uniforms and the 26 cached
  techniques used by the strategies.
- **Presets** (`data/presets/`) — 72 JSON files: 19 defaults + 53 alternates.
- **Localization** (`data/locale/`) — property labels, tooltips, mode names,
  preset names, and descriptions.
- **Tests** (`tests/`) — shader/static contracts, reference models, resource
  lifecycle checks, C++ strategy tests, and optional OBS Python integration.

## OBS/runtime contract

The plugin follows the OBS source/filter lifecycle rather than treating module
loading or compilation as proof that an effect works.

- GPU resources are created and destroyed only with a valid OBS graphics
  context.
- The current filter target is used inside the render lifecycle; recursive
  source-size callbacks are not used for filter dimensions.
- Common parameter binding can disturb mode-specific effect state on some
  backends, so strategies that need it rebind current settings immediately
  afterward. Bloom does this across its multipass pipeline.
- Settings snapshots and render work use bounded synchronization; render
  callbacks avoid filesystem/network I/O and blocking waits.
- Persistent texrenders are reused rather than allocated per frame.
- Expected per-frame rendering is silent. Logging in hot render paths is
  reserved for actionable failures rather than entry/exit traces.
- Runtime validation instantiates the real filter and shader in OBS and checks
  rendered output, not just module loading.

The current runtime harness exercises OBS Studio 32.2.0 on Linux/OpenGL,
including Vidicon temporal persistence, the Trail Decay curve, oversized
particles, Mirage at large radius, Center Spot optical families,
highlight-driven Starburst, large-radius bloom, Dusty Lens light response, and
fixed-in-lens-space contamination.

### Compatible mode-switch texture reuse

At unchanged dimensions and color space, switching optical effects
retains the common input capture and (between non-Vidicon modes) the
shared output target. Both are overwritten before reuse. Effect-specific
scratch targets are still retired, and Vidicon feedback is seeded
before use. Resolution and color-space changes retain the existing
reallocation and failure-backoff policy.

The native recovered-optics regression verifies actual input/output
texture identity and two retained backing targets during a Diffusion
to Diopter switch. HDR/SDR precision checks and the existing
2 → 4 → 2 full-size target count across Diffusion, Vidicon and Diffusion
also passed. At the texture-reuse verification checkpoint, the local CTest suite had 55 passes, no failures,
and one optional obspython integration skip. This is an allocation
lifecycle improvement, not a measured whole-frame speedup. Linux
software OpenGL was used; cross-platform and physical GPU timing
remain unqualified.

#### Optional resource diagnostics

The read-only source procedure
`emulens_resource_stats_v1(out int reused_targets)` returns the
instance's lifetime count of common backing textures retained across
compatible effect-mode changes. The counter is atomic; the callback
does not enter graphics or inspect live texture handles. It counts
reuse events, not allocated bytes or GPU frame-time savings.
Aftermarket can query it without linking emulens. The native
recovered-optics test verified two reuse events via the procedure
and the existing texture-identity checks. That checkpoint
passed 55 tests with one optional obspython skip.

#### Logical color texture memory

The optional read-only source procedure
`mqr_texture_memory_v1(out int owned_color_bytes)` publishes the
last graphics-owned allocation snapshot as a signed byte count.
A negative or unavailable result is not zero. The sum includes only
this instance's actual single-level uncompressed color textures:
noise, common targets, feedback, blur, anamorphic and Bloom pyramid
targets. It excludes borrowed textures, driver padding, other GPU
resources, temporary allocations and system memory. The atomic
snapshot is updated at creation and after resource-mutating render
paths, including failures; the reader never enters graphics.
Inactive instances retain their last published size.

The native 128-square optics regression measured 64 KiB at creation,
192 KiB in SDR Diffusion, 320 KiB in HDR Diffusion and Vidicon,
340.5 KiB in Bloom, and 192 KiB on return to Diffusion. Actual
Aftermarket multi-module GUI qualification displayed 2.1 MiB
(2162688 bytes) for a 512-square instance. The memory-diagnostics checkpoint passed 55 tests
with one optional obspython skip. Logical bytes are not total VRAM;
the bounded per-render metadata scan has not been timed separately.

## License

emulens is licensed under the GNU General Public License version 2 or later
(`GPL-2.0-or-later`), matching OBS Studio's licensing. See [LICENSE](LICENSE).

## Credits

Developed for the OBS Studio community.
