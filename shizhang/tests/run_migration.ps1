param(
    [Parameter(Mandatory=$true)][string]$Workbook,
    [string]$BuildTools=(Join-Path $env:TEMP 'shizhang-build-tools')
)
$ErrorActionPreference='Stop'
$source=(Resolve-Path -LiteralPath $Workbook).Path
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$g=Join-Path $BuildTools 'gnustep\GNUstep\x64\Release'
$zig=Join-Path $BuildTools 'ziglang\zig.exe'
$obj=Join-Path $BuildTools 'native-test.obj'
$exe=Join-Path $BuildTools 'native-test.exe'
$oldPath=$env:PATH
$oldPrefix=$env:GNUSTEP_PATHPREFIX
$oldRoot=$env:GNUSTEP_SYSTEM_ROOT
$oldEncoding=$env:PYTHONIOENCODING
Push-Location -LiteralPath $root
try {
    $env:GNUSTEP_PATHPREFIX=$g
    $env:GNUSTEP_SYSTEM_ROOT=$g
    $env:PYTHONIOENCODING='utf-8'
    $env:PATH="$g\bin;$env:PATH"
    & $zig cc -target x86_64-windows-gnu -Xclang '-fobjc-runtime=gnustep-2.0' -fobjc-arc -fblocks -O2 -g0 "-I$g\include" -DGNUSTEP -DGNUSTEP_WITH_DLL -DGNUSTEP_RUNTIME=1 -D_NONFRAGILE_ABI=1 -D_NATIVE_OBJC_EXCEPTIONS -DHAVE_MODE_T=1 -c tests/migration.m -o $obj
    if ($LASTEXITCODE) {throw 'Objective-C compile failed'}
    & $zig cc -target x86_64-windows-gnu $obj "$g\lib\objc.lib" "$g\lib\gnustep-base.lib" "$g\lib\zlib.lib" -o $exe
    if ($LASTEXITCODE) {throw 'Link failed'}
    & python tests/verify_migration.py $exe $source
    if ($LASTEXITCODE) {throw 'Ledger reconciliation failed'}
} finally {
    Pop-Location
    $env:PATH=$oldPath
    $env:GNUSTEP_PATHPREFIX=$oldPrefix
    $env:GNUSTEP_SYSTEM_ROOT=$oldRoot
    $env:PYTHONIOENCODING=$oldEncoding
}

