# Shared OBS CI qualification

The shared reusable workflow is pinned to obs-plugin-ci `d97fd3f`
(`d97fd3ff0531454db589c60bdf1d83878304d43c`). Its full matrix builds OBS
32.2.0 and 33.0.3 for Linux x86-64, Windows x64 and native macOS
ARM64/Intel. The shared engine provisions the SDK and drives compilation;
the caller adapter defines project build options, effect assets, native test
gates and packaging. The OBS 32.1.0 minimum-version baseline
(`.github/workflows/ci.yml`) runs separately. Release-candidate verification
(`release-audit.yml`) and draft creation (`release-draft.yml`) are pinned
to obs-plugin-ci `27cb7d7`
(`27cb7d756453c3579fdc195c358761a59bff2c1d`). Neither building nor auditing
an archive publishes a release.

Linux builds the pinned SDK with OpenGL, runs the nested CTest suite
(minimum 57 cases, mandatory named GPU/optical and memory tests, only the
pre-existing optional obspython skip), checks rundir and stages the real
module. Native Windows and macOS build against pinned native SDKs; they
do not yet run the Linux-specific OpenGL CTest suite. Native SDK bootstrap
adapted from Unscene 98c4453 and Streaming Media 875f6b1. Native OBS load,
rendering and notarization are not implied by archive success.

Shared test packages use emulens/bin/64bit/emulens.so or .dll and data/
for OBS32, emulens/emulens.so or .dll and data/ for OBS33, and emulens.plugin
on macOS. Each includes LICENSE and all tracked runtime assets. No PDBs
or duplicate module copies in these packages. Binary archives are
read back and checked against the staged tree before the shared checksum
and archive gate. Source tar.gz comes from the checked-out commit,
including public build scripts but excluding private/agent state, and is checked by the
existing source privacy verifier. Its separate PAYLOAD-SHA256SUMS
describes the Linux OBS32 binary package. Existing CPack canary tests
and traditional installers remain unchanged. Do not remove OBS32.1.0
baseline coverage until an equivalent shared minimum-version leg exists.

## December 15, 2026 qualification checkpoint

At `00f5455`, [shared run 48986314255](https://github.com/myrqyry/emulens/actions/runs/48986314255)
passed both Linux legs, both Apple Silicon legs and macOS Intel OBS 33;
macOS Intel OBS 32 was cancelled. Both Windows legs failed compilation
because MSVC C atomic support was not enabled. The separate
[baseline run 48986313836](https://github.com/myrqyry/emulens/actions/runs/48986313836)
passed formatting, Linux native tests and the macOS build, but failed
Windows compilation and the stale 56-test SDK contract assertion.

The contract at `7232635` checks the 57-test floor in both workflows.
The mixed-language build at `6db00fa` applies `/std:c17` and
`/experimental:c11atomics` directly to C sources under MSVC, not C++
sources. The corrected contract passes locally; Windows compilation
requires hosted verification.

At `6db00fa`, the Linux Release rebuild against the local OBS 32.2.0 SDK
passed 57 of 58 registered CTests in 15.95 seconds, with the optional
PythonIntegrationTest skipped. No failures. Native software OpenGL
tests include Timeline and audio-reactive optics. The six installer
safety cases, shared package contracts, shader syntax, render pipeline,
GPU lifecycle and SDK checks passed. The ordinary CMake stage has 75
files; the caller verifies the exact runtime assets and produces both
Linux package layouts from this binary. This is not an OBS 33 runtime
qualification or a fresh Windows/macOS build.

## Historical qualification

Historical qualification: hosted baseline 45908543420 passed all five jobs at 887b290; all three
downloaded runtime artifacts had all 63 assets (Windows CRLF only),
and the CPack source contained 232 verified entries. OBS33.0.1 run
45908543329 passed but had no artifact. The shared matrix passed at source checkpoint `5f85e9b` in
[run 45962931025](https://github.com/myrqyry/emuLens/actions/runs/45962931025);
that result applies to that checkpoint, not subsequent source changes. Existing baseline artifacts lacked a bundled LICENSE and
included Windows PDBs; the shared packages correct those issues.

Historical local qualification: native installed OBS 32.2.0 SDK build, 53 of 54
CTest cases passed (only optional OBS-Python skipped), all six installer
safety cases passed, shared package contract tests passed. The staged
Linux32 archive has 65 regular files: the module, license, and all 63
runtime assets. OBS33 layout was checked using the same local binary;
subsequent shared CI compilation is recorded above; native Windows/macOS runtime qualification remains separate.
