"""Verify the actual device packages, not just the Xcode target definitions."""
from pathlib import Path
import argparse
import hashlib
import plistlib
import stat
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'native-ios'))
from widget_kit import CONTENTS, EXTENSION, PLIST, check_binary, load_kit, require

APP_PATH = 'Payload/Shizhang.app/'
CONFIG = APP_PATH + 'RZPersonal.json'


def inspect_ipa(path, kit_path, personal):
    with zipfile.ZipFile(path) as package:
        names = set(package.namelist())
        require(len(names) == len(package.infolist()), 'Duplicate package members')
        require(package.testzip() is None, 'Corrupt IPA')
        require((CONFIG in names) == personal, 'Private resource mismatch')
        require(all(n.startswith(APP_PATH) and '..' not in n and '\\' not in n for n in names),
                'Invalid package member')
        extra = {n for n in names if '/' in n[len(APP_PATH):]}
        require(extra == {APP_PATH + EXTENSION, APP_PATH + PLIST}, 'Unexpected or missing extension files')
        require({n for n in names if n.lower().endswith('.json')} ==
                {APP_PATH + 'RZLibrary.json'} | ({CONFIG} if personal else set()), 'Unexpected JSON')
        require(not any(n.lower().endswith(('.mobileprovision', '.p12', '.p8', '.key', '.sqlite', '.rzb',
                                            '.csv', '.xlsx', '.db')) for n in names), 'Non-public resource')
        info = plistlib.loads(package.read(APP_PATH + 'Info.plist'))
        require(info['CFBundleIdentifier'] == 'app.shizhang.pocketledger', 'App ID changed')
        require(info['CFBundleDisplayName'] == '日账' and info['CFBundleExecutable'] == 'Shizhang', 'App identity changed')
        require(info['CFBundleURLTypes'][0]['CFBundleURLSchemes'] == ['shizhang'], 'Missing URL scheme')
        require(not info.get('RZCloudContainerIdentifier'), 'No default CloudKit entitlement for sideload builds')
        kit, group = load_kit(kit_path, info)
        require(info.get('RZAppGroup') == group, 'Missing host group identifier')
        for filename in CONTENTS:
            require(package.read(APP_PATH + filename) == kit[filename], 'Different Xcode output ' + filename)
        for filename in ('Shizhang', EXTENSION):
            entry = package.getinfo(APP_PATH + filename)
            require(stat.S_IMODE(entry.external_attr >> 16) == 0o755, 'Executable permissions missing')
            check_binary(package.read(entry), filename == EXTENSION)
        if personal:
            require(stat.S_IMODE(package.getinfo(CONFIG).external_attr >> 16) == 0o600, 'Private resource permissions')
        ext = plistlib.loads(package.read(APP_PATH + PLIST))
        print('Widget IPA PASS', path.name, info['CFBundleShortVersionString'], info['CFBundleVersion'],
              ext['CFBundleIdentifier'], ext['NSExtension']['NSExtensionPointIdentifier'])
        return {name: hashlib.sha256(package.read(name)).digest() for name in names if name != CONFIG}


def check_pair(kit, public, personal, previous):
    common = inspect_ipa(public, kit, False)
    require(common == inspect_ipa(personal, kit, True), 'Different public resources in personal build')
    # Compare inside the process. Never print, cache or write out the configuration.
    with zipfile.ZipFile(previous) as old, zipfile.ZipFile(personal) as new:
        require(old.read(CONFIG) == new.read(CONFIG), 'Personal configuration changed')
        old_info = plistlib.loads(old.read(APP_PATH + 'Info.plist'))
        new_info = plistlib.loads(new.read(APP_PATH + 'Info.plist'))
        for key in ('CFBundleIdentifier', 'CFBundleExecutable', 'CFBundleDisplayName'):
            require(old_info[key] == new_info[key], 'Upgrade identity mismatch')
        require(int(new_info['CFBundleVersion']) > int(old_info['CFBundleVersion']), 'Build number must increase')
    print('Package pair PASS:', len(common), 'identical public files, one unchanged private resource')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('kit', 'public', 'personal', 'previous'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    check_pair(args.kit, args.public, args.personal, args.previous)
