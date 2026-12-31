"""Exercise UIKit on disposable iPhones with in-memory review fixtures only."""
from pathlib import Path
import json
import os
import platform
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
BUNDLE = 'app.shizhang.pocketledger'


def sim(*args, **kwargs):
    return subprocess.check_output(['xcrun', 'simctl', *args], text=True, **kwargs).strip()


def phones():
    available = json.loads(sim('list', 'devices', 'available', '-j'))['devices']
    candidates = []
    for key, devices in available.items():
        if '.iOS-' not in key:
            continue
        version = tuple(map(int, key.split('.iOS-')[-1].split('-')))
        if version[0] >= 26:
            candidates.extend((version, device) for device in devices if device['name'].startswith('iPhone'))
    if not candidates:
        raise RuntimeError('No iOS 26+ simulator installed on this Mac')
    for appearance, preferred in [('light', ('Pro Max', 'Plus')), ('dark', ('SE', '16e', '17e', 'Pro'))]:
        def rank(item):
            version, device = item
            priority = next((i for i, name in enumerate(preferred) if name in device['name']), len(preferred))
            return -priority, version
        version, device = max(candidates, key=rank)
        yield device, appearance, '.'.join(map(str, version))


def check(app, device, appearance, runtime):
    uid = device['udid']
    print('Checking', device['name'], runtime, appearance, flush=True)
    if device['state'] != 'Shutdown':
        raise RuntimeError('Use a stopped simulator on a dedicated CI runner')
    try:
        subprocess.run(['xcrun', 'simctl', 'bootstatus', uid, '-b'], timeout=420, check=True)
        sim('install', uid, app)
        folder = Path(sim('get_app_container', uid, BUNDLE, 'data'))
        result = folder / 'tmp' / 'rz-ui.txt'
        result.unlink(missing_ok=True)
        env = dict(os.environ, SIMCTL_CHILD_SHIZHANG_REVIEW=appearance + '-ui')
        sim('launch', uid, BUNDLE, env=env)
        progress = ''
        for _ in range(180):
            time.sleep(1)
            if not result.exists():
                continue
            current = result.read_text()
            if current != progress:
                print(current, flush=True)
                progress = current
            if current.startswith('PASS'):
                return
            if current.startswith('FAIL'):
                raise RuntimeError(current)
        raise RuntimeError('UI check timed out. Last step: ' + progress)
    finally:
        sim('shutdown', uid)


def main():
    if os.environ.get('GITHUB_ACTIONS') != 'true':
        raise RuntimeError('Run on a disposable GitHub-hosted Mac')
    with tempfile.TemporaryDirectory() as build:
        subprocess.run([
            'xcodebuild', '-project', 'ios/App/App.xcodeproj', '-scheme', 'RizhangNative',
            '-configuration', 'Release', '-sdk', 'iphonesimulator',
            '-destination', 'generic/platform=iOS Simulator', '-derivedDataPath', build,
            'COMPILER_INDEX_STORE_ENABLE=NO', 'ARCHS=' + platform.machine(),
            'OTHER_CFLAGS=$(inherited) -DRZ_UI_CHECKS=1', '-quiet', 'build',
        ], cwd=ROOT, check=True)
        app = Path(build) / 'Build/Products/Release-iphonesimulator/RizhangNative.app'
        for phone, appearance, runtime in phones():
            check(app, phone, appearance, runtime)


if __name__ == '__main__':
    main()
