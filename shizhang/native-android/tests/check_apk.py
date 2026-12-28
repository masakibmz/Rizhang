"""Audit the Android package without reading any personal ledger or signing secret."""
import json
import sys
from pathlib import Path
from zipfile import ZipFile

def check_apk(path: Path):
    with ZipFile(path) as apk:
        names = apk.namelist()
        assert apk.testzip() is None and len(names) == len(set(names))
        assert 'AndroidManifest.xml' in names and 'classes.dex' in names
        assert 'assets/ui/Trash2.png' in names
        forbidden = ('rzpersonal','slot0.json','slot1.json','books.json','books.recovery.json','widget-snapshot',
                     'user-preferences','rz_test','native.backup','android.backup','android.sync',
                     '.sqlite','.csv','.xlsx','.rzb','.jks','.p12','.keystore','.dpapi','.mobileprovision')
        assert not any(k in name.lower() for k in forbidden for name in names)
        library = json.loads(apk.read('assets/RZLibrary.json'))
        assert not {'rows','wallet','debtBases','balances','pendingExpenses','personal','RZPersonal'} & set(library)
        assert len(library['accountTypes']) == 11
        for key in ('tiles','logos'):
            for name in library[key].values():
                assert 'assets/art/'+name+'.png' in names
        cards = library['cardDesigns']
        for card in cards:
            for k in ('file','thumb'):
                assert 'assets/art/'+card[k] in names
        for bank in library['bankCards'].values():
            assert all('assets/art/'+variant['file'] in names for variant in bank)
        assert len([name for name in names if name.endswith('.wav')]) == 4
        native = {name.split('/')[1] for name in names if name.endswith('/libmlkit_google_ocr_pipeline.so')}
        assert {'arm64-v8a','x86_64'} <= native
        for name in names:
            if name.endswith('.dex'):
                dex=apk.read(name)
                assert b'LedgerTest;' not in dex and b'ExchangeTest;' not in dex
                assert b'RZPersonal.json' not in dex
        print(f'Android package PASS: {len(names)} members, {len(cards)} covers, {len(library["tiles"])} icon keys, OCR {sorted(native)}')
        print('No personal preset, ledger, transfer fixture, signing store or test classes.')

if __name__ == '__main__':
    check_apk(Path(sys.argv[1]))
