# Build and verify one empty, installable Android release. Only a public
# certificate enters the APK. The key and its DPAPI envelope never leave Windows.
[CmdletBinding()]
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot 'app\build'),
    [string]$OutputDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path,
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Use PowerShell 7 on Windows for this local signing profile.' }
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$OutputDir = [IO.Path]::GetFullPath($OutputDir)
$tools = Join-Path $env:ANDROID_HOME 'build-tools\35.0.0'
$java = Join-Path $env:JAVA_HOME 'bin\java.exe'
$keytool = Join-Path $env:JAVA_HOME 'bin\keytool.exe'
$signer = Join-Path $tools 'lib\apksigner.jar'
$profileDir = Join-Path $env:LOCALAPPDATA 'Rizhang\android-signing'
$keyFile = Join-Path $profileDir 'rizhang-release.p12'
$envelope = Join-Path $profileDir 'pass.dpapi'
$aliasName = 'rizhang-release'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
if ($profileDir.StartsWith($repo + '\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Signing directory must be outside the repository.' }
function Confirm-RizhangStep([string]$Step) {
    if ($LASTEXITCODE -ne 0) { throw "$Step failed with code $LASTEXITCODE" }
}
if (-not $SkipBuild) {
    Push-Location -LiteralPath $PSScriptRoot
    try {
        & .\gradlew.bat --console=plain "-PrzBuildDir=$BuildDir" app:testDebugUnitTest app:lintRelease app:assembleRelease
        Confirm-RizhangStep 'Android build'
    } finally { Pop-Location }
}
$release = Join-Path $BuildDir 'outputs\apk\release'
$meta = (Get-Content -LiteralPath (Join-Path $release 'output-metadata.json') -Raw -Encoding UTF8 | ConvertFrom-Json)
if ($meta.applicationId -ne 'app.shizhang.pocketledger' -or $meta.variantName -ne 'release' -or $meta.elements.Count -ne 1) {throw 'Unexpected package variant.'}
$part = $meta.elements[0]
if ($part.outputFile -ne 'app-release-unsigned.apk') {throw 'Expected unsigned Gradle release.'}
$inputFile = Join-Path $release $part.outputFile
$null = New-Item -ItemType Directory -Force -Path $OutputDir
$target = Join-Path $OutputDir "Rizhang-Android-$($part.versionName)-b$($part.versionCode).apk"
if (Test-Path -LiteralPath $target) {throw 'Release already exists. Preserve the old file and increment the version.'}
& python -X utf8 (Join-Path $PSScriptRoot 'tests\check_apk.py') $inputFile
Confirm-RizhangStep 'Public asset check'
& (Join-Path $tools 'zipalign.exe') -c -P 16 4 $inputFile
Confirm-RizhangStep 'APK alignment'
$exists = Test-Path -LiteralPath $keyFile
if ($exists -ne (Test-Path -LiteralPath $envelope)) {throw 'Local signing material is incomplete. Do not generate a replacement key.'}
$staged = Join-Path $release ('local-'+[guid]::NewGuid().ToString()+'.apk')
try {
    if (-not $exists) {
        $null = New-Item -ItemType Directory -Force -Path $profileDir
        $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
        & icacls.exe $profileDir /inheritance:r /grant:r ("*"+$sid+':(OI)(CI)F') | Out-Null
        Confirm-RizhangStep 'Signing directory permissions'
        $seed = [Security.Cryptography.RandomNumberGenerator]::GetBytes(36)
        $encrypted = [Security.Cryptography.ProtectedData]::Protect($seed,$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)
        $env:RZ_LOCAL_SIGNING = [Convert]::ToBase64String($seed)
        [IO.File]::WriteAllBytes($envelope,$encrypted)
        & $keytool -genkeypair -alias $aliasName -keyalg RSA -keysize 3072 -validity 12000 -keystore $keyFile -storetype PKCS12 -storepass:env RZ_LOCAL_SIGNING -keypass:env RZ_LOCAL_SIGNING -dname 'CN=Rizhang Android, O=Rizhang' -noprompt
        Confirm-RizhangStep 'Create local update key'
    } else {
        $seed = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($envelope),$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)
        $env:RZ_LOCAL_SIGNING = [Convert]::ToBase64String($seed)
    }
    & $java -jar $signer sign --ks $keyFile --ks-key-alias $aliasName --ks-pass env:RZ_LOCAL_SIGNING --key-pass env:RZ_LOCAL_SIGNING --v4-signing-enabled false --out $staged $inputFile
    Confirm-RizhangStep 'Sign release'
} finally {
    $env:RZ_LOCAL_SIGNING = $null
    if ($null -ne $seed) { [Array]::Clear($seed,0,$seed.Length) }
}
& $java -jar $signer verify --verbose $staged
Confirm-RizhangStep 'Android signature verification'
& (Join-Path $tools 'zipalign.exe') -c -P 16 4 $staged
Confirm-RizhangStep 'Signed APK alignment'
& python -X utf8 (Join-Path $PSScriptRoot 'tests\check_apk.py') $staged
Confirm-RizhangStep 'Signed APK contents'
[IO.File]::Copy($staged, $target, $false)
Remove-Item -LiteralPath $staged
Write-Output "Created $target"
Write-Output (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
