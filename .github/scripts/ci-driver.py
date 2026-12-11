"""Caller-owned EmuLens build/test/package adapter for obs-plugin-ci."""
import os
import plistlib
from pathlib import Path
import shutil
import subprocess
import tarfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_VERSION = "32.2.0"


def run(*args, env=None):
    print("+", *args, flush=True)
    subprocess.run([str(a) for a in args], check=True, env=env)

def files(root):
    paths = list(root.rglob("*"))
    if any(p.is_symlink() for p in paths):
        raise RuntimeError(f"Unexpected symlink in {root}")
    return {p.relative_to(root).as_posix(): p for p in paths if p.is_file()}

def assets():
    # Only tracked runtime files; source-only guidance never ships.
    tracked = subprocess.check_output(["git", "-C", str(ROOT), "ls-files", "data"], text=True).splitlines()
    return {Path(p).relative_to("data").as_posix(): ROOT / p for p in tracked if Path(p).name != "AGENTS.md"}

def verify_assets(data):
    expected = assets()
    actual = files(data)
    if set(actual) != set(expected) or any(actual[n].read_bytes() != expected[n].read_bytes() for n in expected):
        raise RuntimeError(f"Installed asset mismatch: {set(actual) ^ set(expected)}")

def prepare_payload(stage, package, target, version):
    # Explicit packaging ABI policy: new SDK pins do not automatically qualify new layouts.
    if version not in ("32.2.0", "33.0.3"):
        raise ValueError("Unsupported package layout version")
    if target == "linux-x86_64":
        matches = list(stage.glob("lib*/**/obs-plugins/emulens.so"))
        if len(matches) != 1:
            raise RuntimeError(f"Expected one installed Linux module, got {matches}")
        binary = matches[0]
        data = stage / "share/obs/obs-plugins/emulens"
    elif target == "windows-x64":
        binary = stage / "emulens/emulens.dll"
        legacy = stage / "emulens/bin/64bit/emulens.dll"
        if legacy.read_bytes() != binary.read_bytes():
            raise RuntimeError("Windows legacy and modern staged binaries differ")
        data = stage / "emulens/data"
    elif target in ("macos-arm64", "macos-x86_64"):
        bundle = stage / "emulens.plugin"
        data = bundle / "Contents/Resources"
        verify_assets(data)
        binary = bundle / "Contents/MacOS/emulens"
        if not binary.is_file() or not binary.stat().st_size:
            raise RuntimeError("Missing native module")
        info = plistlib.loads((bundle / "Contents/Info.plist").read_bytes())
        if info.get("CFBundleExecutable") != "emulens" or info.get("CFBundlePackageType") != "BNDL":
            raise RuntimeError("Invalid plugin bundle metadata")
        files(bundle)
        shutil.copytree(bundle, package / bundle.name)
        result = package / bundle.name / "Contents/MacOS/emulens"
        shutil.copy2(ROOT / "LICENSE", package / bundle.name / "Contents/Resources/LICENSE")
        return result
    else:
        raise RuntimeError(f"Unsupported target {target}")
    verify_assets(data)
    if not binary.is_file() or not binary.stat().st_size:
        raise RuntimeError("Missing native module")
    dest = package / "emulens"
    module = dest / ("bin/64bit" if version == DEFAULT_VERSION else "") / binary.name
    module.parent.mkdir(parents=True)
    shutil.copy2(binary, module)
    shutil.copytree(data, dest / "data")
    shutil.copy2(ROOT / "LICENSE", dest / "LICENSE")
    return module

def source_export(root, archive, public_name):
    # Commit-owned public sources only; the retained baseline CI also tests the
    # CPack working-tree privacy canaries independently.
    excluded = (".meristem",)
    tracked = subprocess.check_output(["git", "-C", str(ROOT), "ls-files"], text=True).splitlines()
    allowed = [p for p in tracked if p.split("/")[0] not in excluded and Path(p).name not in
               {"AGENTS.md", "ACTIVE_WORK.md", "SESSION-STATE.md"}]
    run("git", "-C", ROOT, "archive", "--format=tar.gz", f"--prefix={public_name}/", "-o", archive, "HEAD", "--", *allowed)
    run("python3", ROOT / "tests/check_source_archive.py", archive)

def verify_gpu_suite(build, prefix, work, env, minimum):
    if list((build / "rundir").rglob("AGENTS.md")):
        raise RuntimeError("Source-only guidance in rundir")
    env["LD_LIBRARY_PATH"] = str(prefix / "lib")
    env["LIBGL_ALWAYS_SOFTWARE"] = "1"
    report = work / "ctest.xml"
    run("ctest", "--test-dir", build / "tests", "--output-on-failure", "--no-tests=error", "--output-junit", report, env=env)
    cases = ET.parse(report).findall(".//testcase")
    required = {"WetLensGpuRenderTest", "PhoneWetGpuRenderTest", "MemLeakTest", "OpticalFlareGpuRenderTest", "OpticalFlareContractTest", "HalationGpuRenderTest", "RecoveredOpticsGpuRenderTest", "AudioOpticsGpuRenderTest"}
    skipped = {c.get("name") for c in cases if c.find("skipped") is not None or c.get("status") in ("notrun", "disabled")}
    if len(cases) < minimum or not required <= {c.get("name") for c in cases} or skipped - {"PythonIntegrationTest"} or any(c.find("failure") is not None or c.find("error") is not None for c in cases):
        raise RuntimeError("Incomplete native/GPU suite")
    print(f"{len(cases)} CTest cases; optional skips: {sorted(skipped)}")
