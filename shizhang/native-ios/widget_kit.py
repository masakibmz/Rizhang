"""Exchange Xcode-built ARM64 code with the local IPA packager. No signing keys."""
from pathlib import Path
import hashlib
import os
import plistlib
import struct
import sys
import zipfile

NATIVE = Path(__file__).resolve().parent
PROJECT = NATIVE.parent / 'ios' / 'App'
PLUGIN = 'PlugIns/RizhangWidget.appex/'
EXTENSION = PLUGIN + 'RizhangWidget'
PLIST = PLUGIN + 'Info.plist'
CONTENTS = ('Shizhang', EXTENSION, PLIST)
MANIFEST = 'widget-build.plist'
MIN_UI_SDK = 26


def require(ok, message):
    if not ok:
        raise ValueError(message)


def inputs_digest():
    # A widget kit includes the host. Refuse to embed stale native code even
    # when a developer rebuilds without incrementing the marketing version.
    inputs = [NATIVE / 'Main.m', *NATIVE.glob('*.h'),
              PROJECT / 'Rizhang.xcconfig', PROJECT / 'App.xcodeproj/project.pbxproj']
    for folder in (PROJECT / 'NativeHost', PROJECT / 'RizhangWidget'):
        inputs.extend(p for p in folder.iterdir() if p.suffix in ('.swift', '.plist', '.entitlements'))
    for name in ('interaction.h', 'ReelTrace.h'):
        inputs.append(NATIVE.parent / 'tests' / name)
    digest = hashlib.sha256()
    for path in sorted(inputs, key=lambda p: p.relative_to(NATIVE.parent).as_posix()):
        digest.update(path.relative_to(NATIVE.parent).as_posix().encode() + b'\0')
        digest.update(path.read_bytes().replace(b'\r\n', b'\n') + b'\0')
    return digest.hexdigest()


def check_binary(binary, extension):
    require(len(binary) > 1024, 'Truncated executable')
    magic, cpu, _, kind, count, commands = struct.unpack_from('<6I', binary)
    require((magic, cpu, kind) == (0xfeedfacf, 0x100000c, 2), 'Expected thin ARM64 Mach-O executable')
    pos, platform, first, sdk = 32, None, None, 0
    frameworks = set()
    for _ in range(count):
        cmd, size = struct.unpack_from('<II', binary, pos)
        require(size >= 8 and pos + size <= len(binary), 'Invalid load command')
        if cmd == 0x32:
            require(size >= 24 and platform is None, 'Invalid LC_BUILD_VERSION')
            platform, _, sdk = struct.unpack_from('<III', binary, pos + 8)
        if cmd == 0x19 and binary[pos+8:pos+24].rstrip(b'\0') == b'__TEXT':
            first = struct.unpack_from('<I', binary, pos + 72 + 48)[0]
        if cmd in (0xc, 0x80000018, 0x8000001f):
            path = binary[pos+24:pos+size].split(b'\0')[0].decode()
            frameworks.add(path.rsplit('/', 1)[-1])
        pos += size
    require(pos == 32 + commands and platform == 2, 'Device iOS build required, not a simulator')
    # The local packager replaces its preview executable with Xcode's host.
    # Check the actual SDK in each binary, independently of the deployment target.
    version = f'{sdk >> 16}.{(sdk >> 8) & 255}'
    product = 'Widget' if extension else 'Host'
    require(sdk >> 16 >= MIN_UI_SDK, f'{product} linked against iOS {version}, need SDK {MIN_UI_SDK}+')
    print(product, 'linked iOS SDK', version)
    require(first and first >= pos, 'Invalid __TEXT section')
    require('WidgetKit' in frameworks, 'Missing WidgetKit linkage')
    if extension:
        require('SwiftUI' in frameworks and b'RizhangWidget' in binary, 'Missing SwiftUI widget implementation')
        # Short Swift strings may be encoded as immediate values. All routes
        # are checked from source by native_project_checks.py as well.
        for route in (b'entry', b'voice'):
            require(b'shizhang://' + route in binary, 'Missing widget deep link')
    else:
        require(b'checkUI:\0' not in binary, 'Simulator checks must not ship in the iPhone build')
        for item in (b'glassButtonConfiguration', b'UIGlassContainerEffect', b'initWithTabs:'):
            require(item in binary, 'Missing native UI binding ' + item.decode())
        for item in (b'RZWidgetBridge', b'reloadLedgerWidgets', b'LedgerSceneDelegate', b'scene:openURLContexts:',
                     b'VNRecognizeTextRequest', b'SFSpeechRecognizer', b'RZBookSwitcher'):
            require(item in binary, 'Missing host binding ' + item.decode())
    return first - pos


def validate(files, info):
    require(set(files) == set(CONTENTS) | {MANIFEST}, 'Unexpected widget build contents')
    manifest = plistlib.loads(files[MANIFEST])
    require(manifest['inputs'] == inputs_digest(), 'Native sources changed. Rebuild the WidgetKit artifact.')
    for name in CONTENTS:
        require(hashlib.sha256(files[name]).hexdigest() == manifest['files'][name], 'Widget artifact checksum mismatch')
    ext = plistlib.loads(files[PLIST])
    app = manifest['host']
    for plist in (app, info, ext):
        require(not plist.get('UIDesignRequiresCompatibility'), 'UI compatibility mode enabled')
    for key in ('CFBundleVersion', 'CFBundleShortVersionString', 'MinimumOSVersion'):
        require(info[key] == app[key] == ext[key], 'App/widget mismatch: ' + key)
    bundle = info['CFBundleIdentifier']
    require(app['CFBundleIdentifier'] == bundle and ext['CFBundleIdentifier'] == bundle + '.widget', 'Bundle ID mismatch')
    require(app['RZAppGroup'] == ext['RZAppGroup'] == 'group.' + bundle, 'App Group mismatch')
    require(ext['CFBundleExecutable'] == 'RizhangWidget' and ext['CFBundlePackageType'] == 'XPC!', 'Invalid extension')
    require(ext['NSExtension']['NSExtensionPointIdentifier'] == 'com.apple.widgetkit-extension', 'Wrong extension kind')
    require(ext['CFBundleSupportedPlatforms'] == ['iPhoneOS'], 'Wrong extension platform')
    for name in ('Shizhang', EXTENSION):
        padding = check_binary(files[name], name == EXTENSION)
        print('ARM64 iPhone', name, len(files[name]), 'bytes, header padding', padding)
    return app['RZAppGroup']


def collect(app, destination):
    host = plistlib.loads((app / 'Info.plist').read_bytes())
    require(host['CFBundleExecutable'] == 'RizhangNative', 'Wrong Xcode scheme')
    require((app / 'RZLibrary.json').is_file() and not (app / 'RZPersonal.json').exists(), 'Expected public resources only')
    files = {'Shizhang': (app / 'RizhangNative').read_bytes(),
             EXTENSION: (app / EXTENSION).read_bytes(), PLIST: (app / PLIST).read_bytes()}
    keys = ('CFBundleIdentifier', 'CFBundleVersion', 'CFBundleShortVersionString', 'MinimumOSVersion',
            'RZAppGroup', 'UIDesignRequiresCompatibility')
    files[MANIFEST] = plistlib.dumps(dict(
        inputs=inputs_digest(), commit=os.environ.get('GITHUB_SHA', 'local'),
        host={key: host[key] for key in keys},
        files={name: hashlib.sha256(data).hexdigest() for name, data in files.items()}))
    validate(files, host)
    destination.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        path = destination / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    print('Verified device host + embedded WidgetKit extension:', host['CFBundleShortVersionString'], host['CFBundleVersion'])


def load_kit(path, info):
    with zipfile.ZipFile(path) as archive:
        members = [entry for entry in archive.infolist() if not entry.is_dir()]
        expected = set(CONTENTS) | {MANIFEST}
        require(len(members) == len(expected) and {m.filename for m in members} == expected, 'Unexpected artifact members')
        require(sum(m.file_size for m in members) < 32 * 1024 * 1024, 'Unexpected artifact size')
        files = {member.filename: archive.read(member) for member in members}
    group = validate(files, info)
    return {name: files[name] for name in CONTENTS}, group


if __name__ == '__main__':
    collect(Path(sys.argv[1]), Path(sys.argv[2]))
