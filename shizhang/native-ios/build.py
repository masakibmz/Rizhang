"""Build an ARM64 preview package. Developer provisioning and signing are performed in Sideloadly."""
from pathlib import Path
import os, tempfile, subprocess, zipfile, struct, stat, shutil, plistlib, json, sys
from sounds.levels import check_cues
from native_resources import copy_native_resources
root=Path(__file__).resolve().parent.parent
cue_files=check_cues()
work=Path(tempfile.gettempdir())/'shizhang-build-tools'
work.mkdir(exist_ok=True)
zig=os.environ.get('ZIG') or shutil.which('zig') or str(work/'ziglang'/'zig.exe')
app=work/'native-package'/'Payload'/'Shizhang.app'
app.mkdir(exist_ok=True,parents=True)
art=work/'RZAssets'
subprocess.run(['node','native-ios/assets.mjs',art],cwd=root,check=True)
# Keep the original app ID, executable and data directory for in-place upgrades.
brand=json.loads(subprocess.check_output(['node','preview-ios/assets.mjs',app],cwd=root))
# Remember the count of unresolved local annotations in app preferences.
privacy=app/'PrivacyInfo.xcprivacy'
manifest=plistlib.loads(privacy.read_bytes())
manifest['NSPrivacyAccessedAPITypes'].append(dict(NSPrivacyAccessedAPIType='NSPrivacyAccessedAPICategoryUserDefaults',
    NSPrivacyAccessedAPITypeReasons=['CA92.1']))
privacy.write_bytes(plistlib.dumps(manifest))
icons=brand['icons']
icon_files=[f'{stem}@{scale}x.png' for stem in icons for scale in (2,3)]
syslibs={
    'System':('/usr/lib/libSystem.B.dylib','__Block_object_assign __Block_object_dispose __NSConcreteStackBlock __NSConcreteGlobalBlock ___stack_chk_guard ___stack_chk_fail _memcpy _memset _sin _cos _sqrt _atan2 _round _floor _fabs _exp ___sincos_stret _bzero _memmove _memcmp _unlink _rename dyld_stub_binder',''),
    'objc':('/usr/lib/libobjc.A.dylib','__objc_empty_cache _objc_alloc _objc_alloc_init _objc_autoreleasePoolPop _objc_autoreleasePoolPush _objc_autoreleaseReturnValue _objc_getProperty _objc_msgSend _objc_msgSendSuper2 _objc_release _objc_retain _objc_retainAutoreleasedReturnValue _objc_retainBlock _objc_setProperty_atomic _objc_storeStrong _objc_unsafeClaimAutoreleasedReturnValue _objc_retainAutoreleaseReturnValue _objc_retainAutorelease _objc_autorelease _objc_retainAutoreleaseReturnValue _objc_enumerationMutation _objc_copyWeak _objc_storeWeak _objc_loadWeakRetained _objc_initWeak _objc_destroyWeak _objc_opt_class _objc_opt_isKindOfClass _objc_opt_new _objc_opt_respondsToSelector _objc_opt_self _objc_opt_respondsToSelector _objc_setProperty_nonatomic _objc_setProperty_nonatomic_copy _objc_setProperty_atomic_copy','NSObject'),
    'CoreFoundation':('', '___CFConstantStringClassReference', ''),
    'Foundation':('', '_NSLog _NSClassFromString _NSTemporaryDirectory _NSURLIsExcludedFromBackupKey','NSArray NSBundle NSFileManager NSNumber NSString NSURL NSDictionary NSProcessInfo NSMutableArray NSMutableDictionary NSMutableString NSRunLoop NSJSONSerialization NSData NSDate NSDateFormatter NSLocale NSUUID NSCalendar NSKeyedArchiver NSKeyedUnarchiver NSRegularExpression NSTextCheckingResult NSURLSession NSURLRequest NSHTTPURLResponse NSXMLParser NSMutableData NSSet NSMutableSet NSCharacterSet NSThread NSOperationQueue'),
    'UIKit':('', '_UIApplicationMain _UIGraphicsGetCurrentContext _UIAccessibilityIsReduceMotionEnabled','UIActivityViewController UIPasteboard UIButton UIColor UIFont UIImage UIImageSymbolConfiguration UIImageView UILabel UIResponder UIScreen UIView UIViewController UIVisualEffectView UIWindow UIScrollView UIControl UIGestureRecognizer UIPanGestureRecognizer UIPinchGestureRecognizer UITapGestureRecognizer UILongPressGestureRecognizer UISwitch UISlider UITab UITabBarController UITabBarItem UIBarButtonItem UINavigationController UIButtonConfiguration UIDatePicker UITextField UISegmentedControl UISearchBar UIAlertController UIAlertAction UISelectionFeedbackGenerator UIImpactFeedbackGenerator UINotificationFeedbackGenerator UIBezierPath UIDocumentPickerViewController UIActivityIndicatorView UITableView UITableViewCell'),
    'z':('/usr/lib/libz.1.dylib','_inflate _inflateEnd _inflateInit2_ _zlibVersion _crc32 _compressBound _compress2 _uncompress',''),
    'QuartzCore':('', '_CACurrentMediaTime _kCATransitionPush _kCATransitionFade _kCATransitionFromTop _kCATransitionFromBottom', 'CATransition CALayer CAShapeLayer CAGradientLayer CADisplayLink'),
    'UniformTypeIdentifiers':('', '', 'UTType'),
    'CloudKit':('', '', 'CKContainer CKDatabase CKRecord CKRecordID CKRecordZone CKRecordZoneID CKServerChangeToken '
        'CKFetchRecordZoneChangesConfiguration CKFetchRecordZoneChangesOperation CKModifyRecordsOperation'),
    'Speech':('', '', 'SFSpeechRecognizer SFSpeechAudioBufferRecognitionRequest SFSpeechRecognitionTask SFSpeechRecognitionResult SFTranscription'),
    'Vision':('', '', 'VNRecognizeTextRequest VNImageRequestHandler VNRecognizedTextObservation VNRecognizedText'),
    'CoreGraphics':('', '_CGImageGetWidth _CGImageGetHeight _CGColorSpaceCreateDeviceRGB _CGColorSpaceRelease _CGBitmapContextCreate _CGContextDrawImage _CGContextRelease _CGContextSaveGState _CGContextRestoreGState _CGContextSetRGBFillColor _CGContextFillRect', ''),
    'PhotosUI':('', '', 'PHPickerFilter PHPickerViewController PHPickerConfiguration'),
    'AVFAudio':('', '_AVAudioSessionCategoryAmbient _AVAudioSessionCategoryRecord _AVAudioSessionRouteChangeNotification '
        '_AVAudioSessionInterruptionNotification _AVAudioSessionInterruptionTypeKey '
        '_AVAudioSessionInterruptionReasonKey _AVAudioSessionMediaServicesWereResetNotification '
        '_AVAudioEngineConfigurationChangeNotification',
        'AVAudioSession AVAudioFile AVAudioFormat AVAudioPCMBuffer AVAudioEngine AVAudioNode AVAudioPlayerNode'),
    'UserNotifications':('', '', 'UNUserNotificationCenter UNMutableNotificationContent UNNotificationRequest UNNotificationSound UNCalendarNotificationTrigger')
}
syslibs['Foundation']=('',syslibs['Foundation'][1]+' _NSRunLoopCommonModes',syslibs['Foundation'][2]+' NSDateComponents NSUserDefaults NSCache NSNotification NSNotificationCenter')
# ARC cleanup, audio FIFO and the Objective-C exception boundary on route loss.
for library,symbol in [('System','__Unwind_Resume _dispatch_queue_create _dispatch_queue_attr_make_with_qos_class '
                         '_dispatch_async _dispatch_time _dispatch_after'),
                       ('objc','___objc_personality_v0 _objc_begin_catch _objc_end_catch _objc_terminate')]:
    path,functions,classes=syslibs[library]
    syslibs[library]=(path,functions+' '+symbol,classes)
syslibs['UIKit']=('',syslibs['UIKit'][1]+' _UIImageJPEGRepresentation _UIApplicationDidBecomeActiveNotification _NSFontAttributeName _NSForegroundColorAttributeName',syslibs['UIKit'][2]+' UISheetPresentationControllerDetent UIAccessibilityCustomAction UIGraphicsImageRenderer UIAction UIMenu')
syslibs['UIKit']=('',syslibs['UIKit'][1],syslibs['UIKit'][2]+' UILayoutGuide UIKeyboardLayoutGuide NSLayoutAnchor NSLayoutDimension NSLayoutConstraint')
# Text-based API interfaces for the linker only. No framework code is redistributed.
for name,(path,func,classes) in syslibs.items():
    path=path or '/System/Library/Frameworks/'+name+'.framework/'+name
    symbols=list(dict.fromkeys(func.split()))+[prefix+c for prefix in ('_OBJC_CLASS_$_','_OBJC_METACLASS_$_') for c in classes.split()]
    (work/('lib'+name+'.tbd')).write_text("""--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '"""+path+"""'
current-version: 1
exports:
  - targets: [ arm64-ios ]
    symbols: [ """+', '.join(symbols)+""" ]
...
""",encoding='ascii')
def run(*args):
    subprocess.run([zig,'cc','-target','aarch64-ios.16.0',*args],cwd=root,check=True)
run('-Oz','-g0','-DRZ_STANDALONE_ABI=1','-fobjc-arc','-fblocks','-Werror','-c','native-ios/Main.m','-o',work/'App.o')
# Use LLVM's Mach-O linker. Leave room for load commands and supply a
# replaceable ad hoc signature. Pass only the output name so Darwin LLD
# cannot store a Windows user profile path as its CodeDirectory identifier.
lld=os.environ.get('LLD') or shutil.which('ld64.lld') or str(work/'rust-lld.exe')
driver=[lld] if Path(lld).stem=='ld64.lld' else [lld,'-flavor','darwin']
subprocess.run([*driver,'-arch','arm64','-platform_version','ios','16.0','26.0',
                '-headerpad','0x1000','-adhoc_codesign','-fixup_chains','-L'+str(work),
                work/'App.o',*['-l'+n for n in syslibs],'-o','Shizhang'],cwd=app,check=True)
binary=(app/'Shizhang').read_bytes()
magic,cpu,sub,kind,count=struct.unpack_from('<5I',binary)
assert (magic,cpu,kind)==(0xfeedfacf,0x100000c,2)
# Catch mismatched Objective-C getter declarations before installing a new build.
assert b'\0hidden\0' not in binary, 'UIView visibility getter must be isHidden'
assert b'UITabBarController' in binary and b'WKWebView' not in binary
for required in (b'_OBJC_CLASS_$_AVAudioEngine',b'_OBJC_CLASS_$_AVAudioPlayerNode',b'_OBJC_CLASS_$_AVAudioPCMBuffer',
                 b'_AVAudioSessionCategoryAmbient',b'_AVAudioSessionInterruptionNotification',b'_AVAudioSessionInterruptionReasonKey',
                 b'_AVAudioSessionMediaServicesWereResetNotification',b'_AVAudioEngineConfigurationChangeNotification',
                 b'isPlaying',b'isRunning',b'setPreferredIOBufferDuration:error:',b'readIntoBuffer:error:',
                 b'scheduleBuffer:completionCallbackType:completionHandler:',b'_objc_begin_catch'):
    assert required+b'\0' in binary, 'Missing audio binding '+required.decode()
for selector in (b'constraintLessThanOrEqualToAnchor:constant:',b'setTranslatesAutoresizingMaskIntoConstraints:',
                 b'searchBarTextDidBeginEditing:',b'searchBarTextDidEndEditing:'):
    assert selector+b'\0' in binary, 'Missing search layout selector '+selector.decode()
for item in (b'RZCategoryTrend',b'RZTrendIndex',b'RZReportBar',b'layoutAxis:',b'selectYearMonth:'):
    assert item+b'\0' in binary, 'Missing trend binding '+item.decode()
for selector in (b'dragOutside',b'dragInside',b'cancelCapture',b'releaseVoice',b'savedDestinations',b'askDeleteBook:'):
    assert selector+b'\0' in binary, 'Missing action '+selector.decode()
for selector in (b'RZPressButton',b'setHighlighted:',b'holdDelete:',b'clearAmount',b'calendarMode:icons:',
                 b'menuWithTitle:image:identifier:options:children:',b'RZSavingsAmount',b'confirmPart',
                 b'applyCapture:source:',b'presentationControllerDidDismiss:',b'picker:didFinishPicking:',
                 b'beginLoadingAfterDismissal:',b'clearRepaymentSuggestion',b'drawCurrencyBar'):
    assert selector+b'\0' in binary, 'Missing native control '+selector.decode()
for selector in (b'pushViewController:animated:', b'popViewControllerAnimated:', b'setHidesBottomBarWhenPushed:',
                 b'navigationController:willShowViewController:animated:', b'setNavigationBarHidden:animated:',
                 b'isNavigationBarHidden', b'setTintAdjustmentMode:',
                 b'animateAlongsideTransitionInView:animation:completion:',
                 b'setViewControllers:animated:', b'toggleCalendar', b'showHistory', b'setAlwaysBounceVertical:'):
    assert selector+b'\0' in binary, 'Missing navigation binding '+selector.decode()
# Lock the SDK-free declarations to the selectors actually emitted by Clang.
for required in (b'_OBJC_CLASS_$_VNRecognizeTextRequest', b'_OBJC_CLASS_$_VNImageRequestHandler',
                 b'_OBJC_CLASS_$_SFSpeechRecognizer', b'_OBJC_CLASS_$_SFSpeechAudioBufferRecognitionRequest',
                 b'_OBJC_CLASS_$_CKContainer', b'_OBJC_CLASS_$_CKFetchRecordZoneChangesOperation',
                 b'_OBJC_CLASS_$_CKModifyRecordsOperation', b'_OBJC_CLASS_$_NSURLSession',
                 b'initWithCGImage:options:', b'performRequests:error:', b'setRecognitionLanguages:',
                 b'setRequiresOnDeviceRecognition:', b'installTapOnBus:bufferSize:format:block:',
                 b'appendAudioPCMBuffer:', b'isFinal', b'isAvailable', b'privateCloudDatabase',
                 b'initWithRecordZoneIDs:configurationsByRecordZoneID:', b'setRecordWasChangedBlock:',
                 b'initForExportingURLs:asCopy:', b'scene:openURLContexts:', b'URLContexts',
                 b'containerURLForSecurityApplicationGroupIdentifier:', b'reloadLedgerWidgets'):
    assert required+b'\0' in binary, 'Missing native binding '+required.decode()
# Inspect the emitted protocol metadata, not just the delegate class name in Info.plist.
for required in (b'UISceneDelegate', b'UIWindowSceneDelegate', b'UIApplicationDelegate'):
    assert b'\x00'+required+b'\x00' in binary, 'Missing UIKit protocol '+required.decode()
pos=32
linked=[]
platform=0
text_start=None
signature=None
for _ in range(count):
    cmd,size=struct.unpack_from('<II',binary,pos)
    if cmd==0x19 and binary[pos+8:pos+24].rstrip(b'\0')==b'__TEXT':
        text_start=struct.unpack_from('<I',binary,pos+72+48)[0]
    if cmd==0x1d:signature=struct.unpack_from('<II',binary,pos+8)
    if cmd==0x32:platform=struct.unpack_from('<I',binary,pos+8)[0]
    if cmd==0xc:linked.append(binary[pos+24:pos+size].split(b'\0')[0].decode())
    pos+=size
assert platform==2 and len(linked)>=5 and not any('WebKit' in n or 'JavaScript' in n for n in linked),(platform,linked)
for framework in ('CoreGraphics','Vision','Speech','AVFAudio','CloudKit','PhotosUI'):
    assert any(path.endswith('/'+framework+'.framework/'+framework) for path in linked), framework
assert text_start and text_start-pos>=4096, 'Insufficient header padding'
assert signature and sum(signature)==len(binary), 'Missing code signature at end of binary'
offset,length=signature
magic,superblob_length,blobs=struct.unpack_from('>III',binary,offset)
assert magic==0xfade0cc0 and superblob_length<=length and blobs>0
assert str(work).encode('utf-8') not in binary[offset:], 'Local build path in ad hoc signature'
print('Mach-O header padding:',text_start-pos,'bytes; LC_CODE_SIGNATURE:',length,'bytes')
print('ARM64 iOS executable',len(binary),linked)
info=dict(CFBundleName=brand['appName'],CFBundleDisplayName=brand['appName'],CFBundleIdentifier=brand['appId'],
    CFBundleDevelopmentRegion='zh_CN',CFBundleExecutable='Shizhang',CFBundleInfoDictionaryVersion='6.0',
    CFBundlePackageType='APPL',CFBundleShortVersionString='0.5.55',CFBundleVersion='72',
    NSMicrophoneUsageDescription='仅在您按住说话时采集语音，用于预填记账草稿。',
    NSSpeechRecognitionUsageDescription='将语音转为可核对的记账草稿。优先在本机识别，联网识别需您另行选择。',
    CFBundleURLTypes=[dict(CFBundleURLName=brand['appId'],CFBundleURLSchemes=['shizhang'])],
    LSRequiresIPhoneOS=True,MinimumOSVersion='16.0',UIDeviceFamily=[1],CFBundleSupportedPlatforms=['iPhoneOS'],
    UIRequiredDeviceCapabilities=['arm64'],UISupportedInterfaceOrientations=['UIInterfaceOrientationPortrait'],
    UIDesignRequiresCompatibility=False,CADisableMinimumFrameDurationOnPhone=True,UIApplicationSceneManifest={
        'UIApplicationSupportsMultipleScenes':False,
        'UISceneConfigurations':{'UIWindowSceneSessionRoleApplication':[
            {'UISceneConfigurationName':'Ledger','UISceneDelegateClassName':'LedgerSceneDelegate'}]}},
    UILaunchScreen={},UIViewControllerBasedStatusBarAppearance=True,UIStatusBarStyle='UIStatusBarStyleLightContent',
    CFBundleIcons={'CFBundlePrimaryIcon':{'CFBundleIconFiles':icons,'UIPrerenderedIcon':True}})
(app/'Info.plist').write_bytes(plistlib.dumps(info))
if '--compile-only' in sys.argv:sys.exit(0)
from widget_kit import EXTENSION, load_kit
version=info['CFBundleShortVersionString']+'-b'+info['CFBundleVersion']
cached_kit=root/'reports'/'widget-kit'/('Rizhang-WidgetKit-'+version+'.zip')
kit={}
if '--widget-kit' in sys.argv and '--app-only' in sys.argv:
    raise SystemExit('Choose either --widget-kit or --app-only')
if '--widget-kit' in sys.argv:
    cached_kit=Path(sys.argv[sys.argv.index('--widget-kit')+1])
if '--app-only' not in sys.argv and ('--widget-kit' in sys.argv or cached_kit.is_file()):
    kit,info['RZAppGroup']=load_kit(cached_kit,info)
    print('Packaging native host and embedded WidgetKit extension')
else:
    print('App-only package. No WidgetKit extension included.')
personal=None
if '--personal' in sys.argv:
    # Read only from the pipe, never from the repository or the asset cache.
    data=json.loads(sys.stdin.buffer.read().decode('utf-8-sig'))
    if not data.get('version') or not data.get('accounts'):raise ValueError('Missing private configuration')
    for item in data['accounts']:
        if not (item.get('name') and item.get('issuer') and item.get('type') in (2,4)
                and type(item.get('cents')) is int and 0<=item['cents']<=999999999999):
            raise ValueError('Invalid private configuration')
    claims=data.get('pendingExpenses',[])
    seen=set()
    for item in claims:
        if not (all(isinstance(item.get(k),str) and item[k] for k in ('key','minute','category','account'))
                and len(item['minute'])==16 and type(item.get('cents')) is int and 0<item['cents']<=999999999999
                and item['key'] not in seen):
            raise ValueError('Invalid pending expense configuration')
        seen.add(item['key'])
    personal=json.dumps(data,ensure_ascii=False,separators=(',',':')).encode('utf-8')
with tempfile.TemporaryDirectory(dir=work) as build:
    dst=Path(build)/'Payload'/'Shizhang.app'
    dst.mkdir(parents=True)
    for f in ['Info.plist','Shizhang',*icon_files,'PrivacyInfo.xcprivacy']:
        shutil.copyfile(app/f,dst/f)
    if kit:
        # Preserve the existing bundle identifier, executable name and local
        # resource set. Only the Apple-built host contains the Swift bridge.
        (dst/'Info.plist').write_bytes(plistlib.dumps(info))
        for name,blob in kit.items():
            target=dst/name
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(blob)
    covers=copy_native_resources(root,art,dst,cue_files)
    output_dir = root.parent if '--release' in sys.argv else root/'reports'/'candidate'
    output_dir.mkdir(parents=True,exist_ok=True)
    # An app-only developer build must never overwrite a release with widgets.
    suffix=('' if kit else '-AppOnly')+('-Personal.ipa' if personal else '.ipa')
    package=output_dir/('Rizhang-Native-'+info['CFBundleShortVersionString']+'-b'+info['CFBundleVersion']+suffix)
    with zipfile.ZipFile(package,'w',zipfile.ZIP_DEFLATED) as z:
        for f in dst.rglob('*'):
            if not f.is_file():continue
            assert f.suffix in ('.plist','.xcprivacy','.png','.json','.txt','') or f.name in cue_files or f.name in covers or (f.name.startswith('rzbank-') and f.suffix=='.jpg')
            entry=zipfile.ZipInfo(f.relative_to(build).as_posix(),(2026,1,1,0,0,0))
            entry.create_system=3
            entry.external_attr=(stat.S_IFREG | (0o755 if f.relative_to(dst).as_posix() in ('Shizhang',EXTENSION) else 0o644))<<16
            z.writestr(entry,f.read_bytes(),compress_type=zipfile.ZIP_DEFLATED)
        if personal:
            entry=zipfile.ZipInfo('Payload/Shizhang.app/RZPersonal.json',(2026,1,1,0,0,0))
            entry.create_system=3
            entry.external_attr=(stat.S_IFREG | 0o600)<<16
            z.writestr(entry,personal,compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(package) as z:
        assert z.testzip() is None
        if kit:
            for name,blob in kit.items():
                assert z.read('Payload/Shizhang.app/'+name)==blob
            assert z.getinfo('Payload/Shizhang.app/'+EXTENSION).external_attr>>16 & 0o111
            assert 'RZAppGroup' in plistlib.loads(z.read('Payload/Shizhang.app/Info.plist'))
    print(package.name,package.stat().st_size)
