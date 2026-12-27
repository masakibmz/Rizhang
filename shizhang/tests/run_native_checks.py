"""Windows host checks for the native UI math, cue assets and GNUstep model."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
work = Path(tempfile.gettempdir()) / 'shizhang-build-tools'
zig = os.environ.get('ZIG') or shutil.which('zig') or work / 'ziglang' / 'zig.exe'
gnu = Path(os.environ.get('GNUSTEP_SYSTEM_ROOT') or work / 'gnustep/GNUstep/x64/Release')
env = dict(os.environ, GNUSTEP_SYSTEM_ROOT=str(gnu), GNUSTEP_PATHPREFIX=str(gnu),
           PATH=str(gnu / 'bin') + os.pathsep + os.environ['PATH'])


def run(*args):
    # Never feed user input or a personal ledger into the model harness.
    subprocess.run(args, cwd=root, env=env, stdin=subprocess.DEVNULL, check=True)


if __name__ == '__main__':
    run(sys.executable, 'tests/native_project_checks.py')
    run(sys.executable, 'native-ios/sounds/levels.py')
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        run(zig, 'cc', 'tests/motion.c', '-O2', '-o', tmp / 'motion.exe')
        run(tmp / 'motion.exe')
        run('node', 'native-ios/assets.mjs', tmp / 'art')
        target = ['-target', 'x86_64-windows-gnu']
        run(zig, 'cc', *target, '-Xclang', '-fobjc-runtime=gnustep-2.0', '-fobjc-arc', '-fblocks',
            '-O2', '-g0', '-I' + str(gnu / 'include'), '-DGNUSTEP', '-DGNUSTEP_WITH_DLL',
            '-DGNUSTEP_RUNTIME=1', '-D_NONFRAGILE_ABI=1', '-D_NATIVE_OBJC_EXCEPTIONS',
            '-DHAVE_MODE_T=1', '-c', 'tests/rizhang.m', '-o', tmp / 'model.obj')
        run(zig, 'cc', *target, tmp / 'model.obj', gnu / 'lib/objc.lib', gnu / 'lib/gnustep-base.lib',
            gnu / 'lib/zlib.lib', '-o', tmp / 'model.exe')
        run(tmp / 'model.exe', tmp / 'art/RZLibrary.json')
