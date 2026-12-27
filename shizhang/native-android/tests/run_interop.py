"""Run both production model implementations against a temporary, synthetic backup."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project.parent / "tests"))
from run_native_checks import run, zig, gnu

with tempfile.TemporaryDirectory(prefix="rz-interop-") as work:
    tmp = Path(work)
    exe = tmp / "interop.exe"
    target = ["-target", "x86_64-windows-gnu"]
    run(zig, "cc", *target, "-Xclang", "-fobjc-runtime=gnustep-2.0", "-fobjc-arc", "-fblocks",
        "-O1", "-g0", "-I" + str(gnu / "include"), "-DGNUSTEP", "-DGNUSTEP_WITH_DLL",
        "-DGNUSTEP_RUNTIME=1", "-D_NONFRAGILE_ABI=1", "-D_NATIVE_OBJC_EXCEPTIONS", "-DHAVE_MODE_T=1",
        "-c", "native-android/tests/Interop.m", "-o", tmp / "exchange.obj")
    run(zig, "cc", *target, tmp / "exchange.obj", gnu / "lib/objc.lib", gnu / "lib/gnustep-base.lib",
        gnu / "lib/zlib.lib", "-o", exe)
    run(exe, "write", tmp)
    gradle = shutil.which("gradle") or project / "gradlew.bat"
    subprocess.run([gradle, "--console=plain", "app:testDebugUnitTest",
                    "-Pinterop=" + str(tmp), *sys.argv[1:]], cwd=project, check=True)
    run(exe, "read", tmp)
