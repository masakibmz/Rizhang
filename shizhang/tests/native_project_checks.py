"""Check the two build routes on a host without Xcode or an iPhone."""
from pathlib import Path
import json
import plistlib
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
project = root / 'ios/App'
pbx = project / 'App.xcodeproj'
host = project / 'NativeHost'
widget = project / 'RizhangWidget'


def plist(path):
    return plistlib.loads(path.read_bytes())


def check():
    settings = {}
    for line in (project / 'Rizhang.xcconfig').read_text('utf-8').splitlines():
        if '=' in line:
            key, value = line.split('=', 1)
            settings[key.strip()] = value.strip()
    app_id = json.loads((root / 'capacitor.config.json').read_bytes())['appId']
    assert settings['RZ_BUNDLE_ID'] == app_id
    assert settings['RZ_APP_GROUP'] == 'group.$(RZ_BUNDLE_ID)'
    assert settings['RZ_CLOUD_CONTAINER'] == 'iCloud.$(RZ_BUNDLE_ID)'
    build = (root / 'native-ios/build.py').read_text('utf-8')
    assert "CFBundleShortVersionString='" + settings['MARKETING_VERSION'] + "'" in build
    assert "CFBundleVersion='" + settings['CURRENT_PROJECT_VERSION'] + "'" in build
    app_info, extension_info = (plist(folder / 'Info.plist') for folder in (host, widget))
    assert app_info['UIDesignRequiresCompatibility'] is False
    assert not extension_info.get('UIDesignRequiresCompatibility')
    assert 'UIDesignRequiresCompatibility=False' in build
    for info in (app_info, extension_info):
        assert info['RZAppGroup'] == '$(RZ_APP_GROUP)'
        assert info['CFBundleShortVersionString'] == '$(MARKETING_VERSION)'
        assert info['CFBundleVersion'] == '$(CURRENT_PROJECT_VERSION)'
    assert extension_info['NSExtension']['NSExtensionPointIdentifier'] == 'com.apple.widgetkit-extension'
    assert app_info['CFBundleURLTypes'][0]['CFBundleURLSchemes'] == ['shizhang']
    assert app_info['RZCloudContainerIdentifier'] == '$(RZ_CLOUD_CONTAINER)'
    for key in ('NSMicrophoneUsageDescription', 'NSSpeechRecognitionUsageDescription'):
        assert app_info[key] and app_info[key] in build
    rights = plist(host / 'RizhangNative.entitlements')
    shared = plist(widget / 'RizhangWidget.entitlements')
    group_key = 'com.apple.security.application-groups'
    assert shared == {group_key: ['$(RZ_APP_GROUP)']} and rights[group_key] == shared[group_key]
    assert rights['com.apple.developer.icloud-services'] == ['CloudKit']
    assert rights['com.apple.developer.icloud-container-identifiers'] == ['$(RZ_CLOUD_CONTAINER)']
    data = (pbx / 'project.pbxproj').read_text('utf-8')
    objects = set(re.findall(r'^\s*([A-F0-9]{24})(?: /\*.*?\*/)? = \{', data, re.M))
    assert not set(re.findall(r'\b[A-F0-9]{24}\b', data)) - objects
    scheme = ET.parse(pbx / 'xcshareddata/xcschemes/RizhangNative.xcscheme')
    for node in scheme.iter('BuildableReference'):
        assert node.attrib['BlueprintIdentifier'] + ' /* RizhangNative */ = {isa = PBXNativeTarget' in data
    for detail in ('PBXTargetDependency', 'PBXCopyFilesBuildPhase', 'Embed App Extensions',
                   'dstSubfolderSpec = 13', 'RizhangWidget.appex', 'com.apple.product-type.app-extension',
                   '$(RZ_BUNDLE_ID).widget', '../../native-ios/Main.m', 'native-ios/native_resources.py'):
        assert detail in data, detail
    for folder in (host, widget):
        sources = sorted(folder.glob('*.swift'))
        assert sources and all(p.name in data for p in sources)
        if shutil.which('swiftc'):
            subprocess.run(['swiftc', '-frontend', '-parse', *sources], check=True)
    source = (widget / 'RizhangWidget.swift').read_text('utf-8')
    for family in ('systemSmall', 'systemMedium', 'accessoryCircular', 'accessoryRectangular'):
        assert '.' + family in source
    for action in ('entry', 'voice', 'ocr'):
        assert 'shizhang://' + action in source
    assert 'WidgetCenter.shared.reloadAllTimelines()' in (host / 'WidgetBridge.swift').read_text('utf-8')
    assert 'widget-snapshot.json' in (widget / 'WidgetData.swift').read_text('utf-8')
    print('Widget project PASS: shared version, targets, group, entitlements, URL schemes and four families')


if __name__ == '__main__':
    check()
