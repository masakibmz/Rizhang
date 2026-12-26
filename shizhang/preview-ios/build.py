"""Build an ARM64 preview package. Developer provisioning and signing are performed in Sideloadly."""
from pathlib import Path
import os, tempfile, subprocess, zipfile, struct, stat, shutil, plistlib, json, sys
root=Path(__file__).resolve().parent.parent
work=Path(tempfile.gettempdir())/'shizhang-build-tools'
work.mkdir(exist_ok=True)
zig=os.environ.get('ZIG') or shutil.which('zig') or str(work/'ziglang'/'zig.exe')
app=work/'package'/'Payload'/'Shizhang.app'
app.mkdir(exist_ok=True,parents=True)
# Keep the original app ID, executable and data directory for in-place upgrades.
brand=json.loads(subprocess.check_output(['node','preview-ios/assets.mjs',app],cwd=root))
icons=brand['icons']
icon_files=[f'{stem}@{scale}x.png' for stem in icons for scale in (2,3)]
syslibs={
    'System':('/usr/lib/libSystem.B.dylib','__Block_object_assign __Block_object_dispose __NSConcreteStackBlock __NSConcreteGlobalBlock ___stack_chk_guard ___stack_chk_fail _memcpy _memset dyld_stub_binder',''),
    'objc':('/usr/lib/libobjc.A.dylib','__objc_empty_cache _objc_alloc _objc_alloc_init _objc_autoreleasePoolPop _objc_autoreleasePoolPush _objc_autoreleaseReturnValue _objc_getProperty _objc_msgSend _objc_msgSendSuper2 _objc_release _objc_retain _objc_retainAutoreleasedReturnValue _objc_retainBlock _objc_setProperty_atomic _objc_storeStrong _objc_unsafeClaimAutoreleasedReturnValue','NSObject'),
    'CoreFoundation':('', '___CFConstantStringClassReference', ''),
    'Foundation':('', '_NSClassFromString _NSTemporaryDirectory _NSURLIsExcludedFromBackupKey','NSArray NSBundle NSFileManager NSNumber NSString NSURL NSDictionary NSProcessInfo'),
    'UIKit':('', '_UIApplicationMain','UIActivityViewController UIButton UIColor UIFont UIImage UIImageSymbolConfiguration UIImageView UILabel UIResponder UIScreen UIView UIViewController UIVisualEffectView UIWindow'),
    'WebKit':('', '', 'WKContentWorld WKWebView WKWebViewConfiguration')
}
# Text-based API interfaces for the linker only. No framework code is redistributed.
for name,(path,func,classes) in syslibs.items():
    path=path or '/System/Library/Frameworks/'+name+'.framework/'+name
    symbols=func.split()+[prefix+c for prefix in ('_OBJC_CLASS_$_','_OBJC_METACLASS_$_') for c in classes.split()]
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
run('-Oz','-g0','-fobjc-arc','-fblocks','-Werror','-c','preview-ios/App.m','-o',work/'App.o')
# Use LLVM's Mach-O linker. Leave room for load commands and supply a
# replaceable ad hoc signature. The provisioning signature is added on install.
lld=os.environ.get('LLD') or shutil.which('ld64.lld') or str(work/'rust-lld.exe')
driver=[lld] if Path(lld).stem=='ld64.lld' else [lld,'-flavor','darwin']
subprocess.run([*driver,'-arch','arm64','-platform_version','ios','16.0','26.0',
                '-headerpad','0x1000','-adhoc_codesign','-fixup_chains','-L'+str(work),
                work/'App.o',*['-l'+n for n in syslibs],'-o',app/'Shizhang'],check=True)
binary=(app/'Shizhang').read_bytes()
magic,cpu,sub,kind,count=struct.unpack_from('<5I',binary)
assert (magic,cpu,kind)==(0xfeedfacf,0x100000c,2)
# Catch mismatched Objective-C getter declarations before installing a new build.
assert b'\0isHidden\0' in binary and b'\0hidden\0' not in binary, 'UIView visibility getter must be isHidden'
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
assert platform==2 and len(linked)>=6,(platform,linked)
assert text_start and text_start-pos>=4096, 'Insufficient header padding'
assert signature and sum(signature)==len(binary), 'Missing code signature at end of binary'
offset,length=signature
magic,superblob_length,blobs=struct.unpack_from('>III',binary,offset)
assert magic==0xfade0cc0 and superblob_length<=length and blobs>0
print('Mach-O header padding:',text_start-pos,'bytes; LC_CODE_SIGNATURE:',length,'bytes')
print('ARM64 iOS executable',len(binary),linked)
info=dict(CFBundleName=brand['appName'],CFBundleDisplayName=brand['appName'],CFBundleIdentifier=brand['appId'],
    CFBundleDevelopmentRegion='zh_CN',CFBundleExecutable='Shizhang',CFBundleInfoDictionaryVersion='6.0',
    CFBundlePackageType='APPL',CFBundleShortVersionString='0.2.4',CFBundleVersion='8',
    LSRequiresIPhoneOS=True,MinimumOSVersion='16.0',UIDeviceFamily=[1],CFBundleSupportedPlatforms=['iPhoneOS'],
    UIRequiredDeviceCapabilities=['arm64'],UISupportedInterfaceOrientations=['UIInterfaceOrientationPortrait'],
    UIDesignRequiresCompatibility=False,UIApplicationSceneManifest={
        'UIApplicationSupportsMultipleScenes':False,
        'UISceneConfigurations':{'UIWindowSceneSessionRoleApplication':[
            {'UISceneConfigurationName':'Ledger','UISceneDelegateClassName':'LedgerSceneDelegate'}]}},
    UILaunchScreen={},UIViewControllerBasedStatusBarAppearance=True,UIStatusBarStyle='UIStatusBarStyleLightContent',
    CFBundleIcons={'CFBundlePrimaryIcon':{'CFBundleIconFiles':icons,'UIPrerenderedIcon':True}})
(app/'Info.plist').write_bytes(plistlib.dumps(info))
if '--compile-only' in sys.argv:sys.exit(0)
with tempfile.TemporaryDirectory(dir=work) as build:
    dst=Path(build)/'Payload'/'Shizhang.app'
    dst.mkdir(parents=True)
    for f in ['Info.plist','Shizhang',*icon_files,'PrivacyInfo.xcprivacy']:
        shutil.copyfile(app/f,dst/f)
    shutil.copytree(root/'dist',dst/'www')
    html=dst/'www'/'index.html'
    # A classic script runs directly from the read-only bundle, including on iOS file: origins.
    s=html.read_text('utf-8').replace('type="module" crossorigin','defer').replace('rel="stylesheet" crossorigin','rel="stylesheet"')
    html.write_text(s,encoding='utf-8')
    assert len(list((dst/'www').rglob('*.js')))==1, 'Bundle must have one JS entry point'
    package=root.parent/('Rizhang-iPhone-'+info['CFBundleShortVersionString']+'-b'+info['CFBundleVersion']+'.ipa')
    with zipfile.ZipFile(package,'w',zipfile.ZIP_DEFLATED) as z:
        for f in dst.rglob('*'):
            if not f.is_file():continue
            assert f.suffix in ('.plist','.xcprivacy','.png','.js','.html','.css','.svg','')
            entry=zipfile.ZipInfo(f.relative_to(build).as_posix(),(2026,1,1,0,0,0))
            entry.create_system=3
            entry.external_attr=(stat.S_IFREG | (0o755 if f.name=='Shizhang' else 0o644))<<16
            z.writestr(entry,f.read_bytes(),compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(package) as z:assert z.testzip()==None
    print(package.name,package.stat().st_size)
