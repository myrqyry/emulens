"""Plugin requirements for the shared native and Linux CI adapters."""
import importlib.util
from pathlib import Path
# Pinned shared adapter contract: verify_payload(stage, module, target, version, assets, license_bytes) -> Path.
from native_caller import verify_payload

spec = importlib.util.spec_from_file_location("project_payload", Path(__file__).with_name("ci-driver.py"))
driver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(driver)
MODULE = "emulens"
LINUX_BUILD_CONFIG = "RelWithDebInfo"
SOURCE_PACKAGE = True


def configure(root, work, target, version):
    return ["-DEMULENS_EXTERNAL_SDK=ON", "-DEMULENS_BUILD_OBS_FROM_SOURCE=OFF",
            "-DENABLE_QT=OFF", "-DENABLE_FRONTEND_API=OFF",
            f"-DENABLE_TESTING={'ON' if target == 'linux-x86_64' else 'OFF'}"]


def stage(root, installed, payload, target, version):
    binary = driver.prepare_payload(installed, payload, target, version)
    verified = verify_payload(payload, MODULE, target, version,
                              {n: p.read_bytes() for n, p in driver.assets().items()}, (root / "LICENSE").read_bytes())
    if verified != binary:
        raise ValueError("Unexpected staged binary")
    return verified


def linux_test(root, work, build, binary, prefix, env, minimum, config):
    driver.verify_gpu_suite(build, prefix, work, env, minimum)


def source_export(root, archive, public_name):
    driver.source_export(root, archive, public_name)
