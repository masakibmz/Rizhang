"""Public resources used by Main.m on both native build paths."""
from pathlib import Path
import json
import os
import plistlib
import re
import shutil
import subprocess

from sounds.levels import check_cues


def copy_native_resources(root, art, dst, cue_files):
    for fname in cue_files:
        shutil.copyfile(root/'native-ios'/'sounds'/fname,dst/fname)
    library=json.loads((art/'RZLibrary.json').read_bytes())
    covers=set()
    for design in library['cardDesigns']:
        for field,folder,prefix in [('file',root/'native-ios'/'covers','rzcover-'),('thumb',art,'rzthumb-')]:
            name=design[field]
            assert name==prefix+design['id']+'.jpg' and Path(name).name==name and name not in covers
            covers.add(name)
            shutil.copyfile(folder/name,dst/name)
    assert {p.name for p in (root/'native-ios'/'covers').glob('*.jpg')}=={c['file'] for c in library['cardDesigns']}
    tiles={name+'.png' for name in library['tiles'].values()}
    assert tiles and all((art/name).is_file() for name in tiles), 'Missing category artwork'
    for variants in library['bankCards'].values():
        for design in variants:
            fname=design['file']
            assert Path(fname).name==fname and fname.startswith('rzbank-') and fname.endswith('.jpg')
            shutil.copyfile(art/fname,dst/fname)
    # The build cache can outlive several releases. Package only assets
    # referenced by the current catalogue, never arbitrary local files.
    svg = (root.parent / 'banmei-web/dist/categories.svg').read_text('utf-8')
    symbols = {f'rz-{name}.png' for name in re.findall('<symbol id="([^"]+)"', svg)
               if not name.startswith('logo-')}
    logos = {f'{name}.png' for name in library['logos'].values()}
    fixed = {'RZLibrary.json', 'lucide-license.txt', 'lobe-icons-license.txt', 'chip.png', 'grain.png'}
    cards = {f'card-{i}.png' for i in range(8)}
    for name in sorted(symbols | logos | tiles | fixed | cards):
        assert Path(name).name == name
        shutil.copyfile(art / name, dst / name)
    return covers


def prepare_xcode_resources():
    root = Path(__file__).resolve().parents[1]
    dst = Path(os.environ['TARGET_BUILD_DIR']) / os.environ['UNLOCALIZED_RESOURCES_FOLDER_PATH']
    art = Path(os.environ['DERIVED_FILE_DIR']) / 'RZAssets'
    dst.mkdir(parents=True, exist_ok=True)
    subprocess.run(['node', 'native-ios/assets.mjs', art], cwd=root, check=True)
    copy_native_resources(root, art, dst, check_cues())
    manifest = dict(NSPrivacyTracking=False, NSPrivacyTrackingDomains=[],
                    NSPrivacyCollectedDataTypes=[], NSPrivacyAccessedAPITypes=[dict(
                        NSPrivacyAccessedAPIType='NSPrivacyAccessedAPICategoryUserDefaults',
                        NSPrivacyAccessedAPITypeReasons=['CA92.1'])])
    (dst / 'PrivacyInfo.xcprivacy').write_bytes(plistlib.dumps(manifest))


if __name__ == '__main__':
    prepare_xcode_resources()
