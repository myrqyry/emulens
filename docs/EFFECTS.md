# Optical behavior and controls

## Notable controls and optical behavior

### Vidicon Trail Decay

**Trail Decay** is a perceptual persistence control rather than a raw per-frame
feedback coefficient. Persistence is time-normalized so the trail duration is
stable across frame rates.

- `0.50` — short but clearly visible persistence
- `0.80` — natural/default tube persistence
- `0.90` — longer trail
- `0.95` — long trail
- `0.99` — very long but still decaying
- `1.00` — intentional indefinite hold

The feedback buffer stores trail energy rather than repeatedly re-exposing the
whole source frame. Per-channel temporal lag allows red to persist longer than
blue without faking channel lag through spatial offsets.

Scene collections carrying the recognizable dead legacy Vidicon combination
are migrated to the current tube defaults. Ordinary customized Vidicon
settings are not reset.

### Bloom / Dusty Lens

Bloom uses a bright-pass extraction, multilevel downsample/upsample pyramid,
and final combine stage. Its lens-contamination controls model light
interacting with the optical surface rather than a dirt texture painted over
the frame:

- **Dust Amount** — amount of fixed contamination revealed by captured light.
- **Dust Scale** — size of the grime/smudge structure.
- **Dust Contrast** — definition of the contamination pattern.
- **Veiling Glare** — broad light scatter through fine contamination.
- **Dust Specular Glint** — sharper glints from lit contamination.
- **Lens Surface Layers** — number of fixed dirt/smudge scales used to build
  the optical-surface pattern.
- **Refraction Amount / Refraction Scale** — chromatic/light displacement driven
  by the local gradient of the contamination pattern.
- **Ghost Amount / Scale / Tint** — axis-centered reflections of extracted highlights.
- **Lens Elements / Ghost Color Dispersion** — adjust the number of optical reflections (1–6) and their spectral coloration.
- **Anamorphic** — stretched optical response for streak-like bloom.
- **Highlights Only** — restricts the combine toward extracted highlights.

With no extracted highlight energy, the contamination response stays dormant.
The pattern is fixed in lens space rather than drifting like particles.
Large-radius pyramid sampling treats samples outside the image as black instead
of replicating frame edges.

Bloom is a multipass strategy: mode-specific uniforms are rebound after common
parameter binding for each relevant pass so live UI changes reach extraction,
blur/pyramid, and combine techniques.

### Center Spot

The **Outer Optic** selector chooses how the ring surrounding the clear center
is constructed:

- **Soft Diffusion**
- **Diopter**
- **Radial Zoom**

The inner spot remains genuinely clear; blur/zoom behavior belongs to the outer
annulus.

### Starburst

Starburst ray reach is driven by highlight energy. Strong point highlights
produce longer/brighter rays while weaker highlights fall off instead of being
allowed to smear farther through a distance-lowered threshold. Point count,
rotation, ray length, thickness, smoothness, Ray Color Dispersion, pulse,
anamorphic mode, colorization, samples, and blend mode remain independently
tunable. Spectral color affects the captured highlight rays, not the original image.

### Mirage

Mirage uses mirrored boundary sampling at large **Radius** values. Out-of-frame
coordinates fold back into the image, so large displacements remain populated
instead of producing black wedges from zero valid samples.

### Particles

Large particles compensate their energy as size increases and use bounded
screen-style compositing. Dense overlaps therefore retain visible particle
structure instead of turning into opaque white blobs.

### Water-on-lens effects

**Wet Lens** uses stationary, seed-deterministic water beads to refract
the live source image. Captured highlights produce rim glints and subtle
chromatic separation. Coverage, bead size/stretch, refraction, light
response, and pattern seed are adjustable; **Clean Raindrops** and
**Night Window** provide starting points. Zero coverage leaves the frame
unchanged. It does not simulate flowing or merging droplets.

**Phone Wet Lens** uses broader, irregular wet-surface regions with
refracted imagery, illuminated contours, veiling glare, and directional
light ribbons derived from actual source highlights. Controls include
coverage, patch scale, contour strength, refraction, ribbon strength/reach,
glow, angle, and pattern. Presets include **Wet Phone Camera**,
**Rain on Streetlights**, and **Heavy Wet Optics**. The pattern remains
stationary; a dark source cannot generate bright ribbons on its own.

Both modes have isolated OBS/OpenGL pixel tests, including refraction,
light response, pattern stability, and alpha handling. These do not
establish real-time performance for every live scene or GPU.

## Cinema Diffusion, Diopter, and Film Halation

Cinema Diffusion is an artistic optical approximation, not a calibrated
measurement of any particular manufacturer's glass. It separately accumulates
local detail softening and luminance-thresholded neighboring highlight scatter.
Strength zero is an exact pass-through; radius is in source pixels; Digital
Diffusion has no additive highlight-scatter component. Black Net rotates a
stationary weave in lens coordinates.

Diopter places a full-field, split, strip or letterbox glass region over the
source. Rotation, position and feather define the clear/affected boundary.
Magnification, defocus and chroma change the sampled image inside the region.
Its multi-radius defocus kernel avoids exact cancellation on the tested
8-pixel periodic checkerboard. It is an image-space effect, not a depth-based
refocus operation.

Film Grit's optional halation scatters alpha-weighted light from bright neighbors
into a warm-red secondary exposure. Existing grit settings retain their prior
values, with halation disabled. The **Grit: Halation Stock** preset enables it.

Linux OBS/OpenGL tests exercise these effects through actual filter settings
and captured pixel output, including disabled identity, threshold suppression,
clear-region preservation, radius response and no opaque-fixture alpha changes.
The native render pipeline retains the OBS destination color space and
uses floating-point intermediates for high-precision SDR and HDR. An actual
OpenGL pixel regression verifies exact neutral Diffusion output in scRGB
(including values above SDR white) and high-precision SDR, including format
changes at a fixed resolution. This is not a claim of complete HDR effect
qualification: active artistic effects may intentionally clamp or reshape
highlights. Physical lens calibration, per-effect HDR behavior, simultaneous
mixed-color-space outputs, transparent-source edge behavior, sustained GPU
timing and other graphics backends are not yet qualified.


## Audio-reactive optics

Handheld, Starburst and Vidicon expose an **Audio reaction** group. On
an audio input, add HyperDSP Transient (broadband or multiband). In the
optics filter select the audio input, its named transient filter, the
response band and reaction strength. All selects the strongest positive
onset in multiband mode and also works with broadband Transient. Low,
Mid and High require multiband telemetry.

- Handheld adds a bounded vertical camera impact (up to 3.5% of frame
  height before the existing inertia model), without replacing manual drift.
- Starburst adds up to 2 intensity units to the existing diffraction
  response, respecting its normal bounds.
- Vidicon moves trail decay toward 0.95 on positive onsets, preserving
  higher manual values and never creating the permanent hold endpoint.

No input is selected by default. Zero strength, missing/disabled
providers, stale data (500 ms), wrong band kind and invalid frames
restore the manual response. Handheld inertia and existing tube history
can settle naturally. The parent audio source is stored by UUID; a filter
rename requires reselecting the filter. Presets and saved optical
parameters are not rewritten by live modulation.

The optional local integration reuses the Synapse header-only HyperDSP
v1 reader, identical to the Framerot copy. There is no extra analyzer
or load-time HyperDSP dependency. One pending asynchronous task per
instance polls at up to about 30 Hz; copied results are applied at
render rate, not sample-clock scheduled. Real OBS/OpenGL tests exercise
rendered output and fallback for all three modes. Sustained stream
performance and Windows/macOS runtime remain unqualified.

### Timeline reaction

The same three optical modes can independently receive Timeline audience
energy or authored musical intent (beat, accent, vocal phrase, lyric
emphasis, chorus, breakdown, transition, silence tension). Select a
signal and 0–100% strength in Timeline reaction; Off is the default.
The normalized contribution adds to positive HyperDSP onset and is
clamped to 0–1 before the existing mode-specific response. No audio
UUID, additional analyzer, or mandatory peer is required. The existing
single pending worker task polls at approximately 30 Hz when enabled;
snapshots retain provider timestamps and expire at 750 ms for audience
or before 100 ms for music intent. Saved manual controls remain intact.
This is GUI-clock authored modulation, not sample-accurate timing.

### Beatmap artwork tint

Starburst, Light Leak and Bloom expose a **Beatmap artwork tint** group
for optional palette tinting from a visible Rhythm Workshop key overlay
(`jkps.key-overlay`). Enable the artwork panel or adaptive artwork colors
on the overlay, select the source, choose one of six palette roles
(Artwork accent, Surface, Secondary, Tonal accent, Highlight, Text), and
set **Tint strength** (0–100%). The selected encoded sRGB color blends
with the primary manual tint while preserving manual alpha and saved
settings. Starburst requires **Colorize Rays**. Light Leak's separate
color-shift endpoint and Bloom's ghost color remain manual.

The source is bound by UUID, so renaming it preserves the route. Sampling
runs on the existing off-render control task and applies to SDR sRGB
rendering only. Missing, hidden, disabled, removed or stale artwork
falls back to the manual tint.
