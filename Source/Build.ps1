param([string]$Version, [string]$Changes, [switch]$UItest)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$build=(New-Item -ItemType Directory -Force 'tmp\build').FullName
$env:TMP=$env:TEMP=$build
$release=(New-Item -ItemType Directory -Force 'Release').FullName
$toolName='llvm-mingw-20261215-ucrt-x86_64'
$tool=Join-Path (Get-Location).Path "tmp\$toolName\bin"
function Get-SKeysDigest([string]$path) {
    $hash=[System.Security.Cryptography.SHA256]::Create()
    $stream=[IO.File]::OpenRead($path)
    try { return [BitConverter]::ToString($hash.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $hash.Dispose() }
}
if (!(Test-Path "$tool\clang++.exe")) {
    $archive="$build\llvm-mingw.zip"
    Write-Host 'Downloading pinned LLVM-MinGW build tools...'
    curl.exe -fsSL --retry 2 -o $archive "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$toolName.zip"
    if ($LASTEXITCODE -ne 0 -or (Get-SKeysDigest $archive) -ne '3A8A99A53BA23F48E8F9C41214E3170A97AEB1B0B7D9DD2EB4E2C514669A2797') {throw 'Compiler archive unavailable or checksum mismatch'}
    tar.exe -xf $archive -C tmp
    if($LASTEXITCODE){throw 'Failed to extract compiler'}
}
$env:PATH=$tool+';'+$env:PATH
$encoding=New-Object System.Text.UTF8Encoding($false)
$verFile=Join-Path $PSScriptRoot 'version.h'
$previous=[IO.File]::ReadAllText($verFile)
$existing=[regex]::Match($previous,'SK_VERSION "([0-9.]+)"').Groups[1].Value
if(!$Version -and $Changes) {
    $v=[version]$existing
    $Version=('{0}.{1}.{2}' -f $v.Major,$v.Minor,($v.Build+1))
}
if(!$Version){$Version=$existing}
if($Version -notmatch '^\d{1,4}\.\d{1,4}\.\d{1,4}$'){throw 'Version must be numeric X.Y.Z'}
if($Version -ne $existing -and (!$Changes -or [version]$Version -le [version]$existing)){throw 'For an update pass a higher -Version and -Changes "..."'}
if($Changes -match '[\r\n]'){throw 'Keep the update on one line'}
try {
    $contents=('#define SK_FILEVER '+$Version.Replace('.',',')+",0"+[Environment]::NewLine+'#define SK_VERSION "'+$Version+'"'+[Environment]::NewLine)
    [IO.File]::WriteAllText($verFile,$contents,$encoding)
    & .\Source\Icon\Build-Ico.bat
    if($LASTEXITCODE){throw 'Icon build failed'}
    foreach($bits in @(64,32)){
     $cpu=if($bits -eq 64){'x86_64'}else{'i686'}
     & "$cpu-w64-mingw32-windres.exe" --codepage=65001 -I Source -O coff -i Source/TSF/service.rc -o "tmp/build/tip$bits.o"
     if($LASTEXITCODE){throw 'service resource failed'}
     & "$cpu-w64-mingw32-clang++.exe" -std=c++17 -static -O2 -Wall -Wextra -Werror -s -shared Source/TSF/service.cpp Source/TSF/service.def "tmp/build/tip$bits.o" -o "tmp/build/SKeysTSF$bits.dll" '-Wl,--kill-at,--no-insert-timestamp' -luser32 -lole32 -loleaut32 -luuid -ladvapi32
     if($LASTEXITCODE){throw "TSF $bits failed"}
    }
    if($UItest){
    foreach($bits in @(64,32)){
     $cpu=if($bits -eq 64){'x86_64'}else{'i686'}
     & "$cpu-w64-mingw32-clang++.exe" -std=c++17 -static -O1 -Wall -Wextra -Werror Source/tests/tsf.cpp -o "tmp/build/tsf-test$bits.exe" -luser32 -lole32 -loleaut32 -luuid -ladvapi32
     if($LASTEXITCODE){throw "TSF $bits compile failed"}
     & ".\tmp\build\tsf-test$bits.exe" ".\tmp\build\SKeysTSF$bits.dll"; "TSF $bits exit=$LASTEXITCODE"
     if($LASTEXITCODE){throw "TSF $bits tests failed"}
    }
    }
    & "$tool\windres.exe" --codepage=65001 -I Source -O coff -i Source/resources.rc -o tmp/build/resources.o
    if($LASTEXITCODE){throw 'Resources failed'}
    $flags=@('-std=c++17','-static','-O2','-Wall','-Wextra','-Werror','-s','-Wl,--no-insert-timestamp')
    $updateLibs=@('-lwinhttp','-lbcrypt','-lwintrust','-lcrypt32','-lversion')
    if($UItest){. "$PSScriptRoot\tests\Update.ps1"}
    $argsUI=@('-municode','-mwindows','Source/main.cpp','tmp/build/resources.o','-lcomctl32','-lgdi32','-luser32','-lshell32','-lole32','-loleaut32','-luuid','-ladvapi32','-lcomdlg32','-loleacc','-luxtheme','-lgdiplus')
    & "$tool\clang++.exe" @flags Source/tests/engine.cpp tmp/build/resources.o -o tmp/build/test.exe -ladvapi32
    if($LASTEXITCODE){throw 'Compile test failed'}
    & "$build\test.exe"
    if($LASTEXITCODE){throw 'Core checks failed'}
    & "$tool\clang++.exe" @flags Source/tests/roundtrip.cpp tmp/build/resources.o -o tmp/build/roundtrip.exe -ladvapi32
    if($LASTEXITCODE){throw 'Compile roundtrip checks failed'}
    if($UItest){
        & "$tool\clang++.exe" @flags Source/tests/clipboard.cpp -o tmp/build/cliptest.exe -luser32 -lole32 -loleaut32 -luuid -ladvapi32 -loleacc
        if($LASTEXITCODE){throw 'Compile clipboard checks failed'}
        & "$build\cliptest.exe"
        if($LASTEXITCODE){throw "Isolated clipboard checks failed ($LASTEXITCODE)"}
        & "$tool\clang++.exe" @flags -DSK_QA @argsUI @updateLibs -o tmp/build/qa.exe
        if($LASTEXITCODE){throw 'Compile UI test failed'}
        $qa=Start-Process "$build\qa.exe" -PassThru -WindowStyle Hidden
        if(!$qa.WaitForExit(60000) -or $qa.ExitCode){throw 'UI checks failed. See tmp/build/ui.log'}
        Get-Content -LiteralPath "$build\ui.log" -Encoding utf8
    }
    & "$tool\clang++.exe" @flags @argsUI @updateLibs -o tmp/build/S-Keys.exe
    if($LASTEXITCODE){throw 'Application build failed'}
    if($env:SKEYS_SIGN_THUMBPRINT){
        & "$PSScriptRoot\Sign.ps1" -File "$build\S-Keys.exe" -Thumbprint $env:SKEYS_SIGN_THUMBPRINT
    }
    & "$build\roundtrip.exe" 'tmp\build\S-Keys.exe'
    if($LASTEXITCODE){throw 'Bundled assets, input or undo checks failed'}
    $exe=Get-Item "$build\S-Keys.exe"
    if($exe.VersionInfo.FileVersion -ne $Version -or $exe.VersionInfo.CompanyName -ne 'Vũ Hà Sơn'){throw 'File version or developer mismatch'}
    $readme=Join-Path (Get-Location).Path 'README.md'
    $text=[IO.File]::ReadAllText($readme)
    if($Changes -and !$text.Contains('<!-- updates -->')){throw 'Missing README history marker'}
    if($Changes){
        $line="### $Version · "+(Get-Date -Format 'dd/MM/yyyy')+[Environment]::NewLine+[Environment]::NewLine+'- '+$Changes.Trim()
        if(!$text.Contains($line)){$text=$text.Replace('<!-- updates -->','<!-- updates -->'+[Environment]::NewLine+[Environment]::NewLine+$line)}
    }
    $text=[regex]::Replace($text,'<!-- current -->[0-9.]+','<!-- current -->'+$Version)
    $target=Join-Path $release 'S-Keys.exe'
    try {
        Copy-Item -LiteralPath $exe.FullName -Destination $target -Force -ErrorAction Stop
    } catch {
        # A running image can be renamed on Windows. Keep the old EXE alive
        # under tmp/build and never terminate a user's running keyboard.
        $old=Get-Item -LiteralPath $target
        $backup=Join-Path $build ('loaded-'+[Guid]::NewGuid().ToString('N')+'.exe')
        $base=[IO.Path]::GetFullPath((Get-Location).Path)
        if($old.FullName -ne (Join-Path $base 'Release\S-Keys.exe') -or
           [IO.Path]::GetDirectoryName($backup) -ne (Join-Path $base 'tmp\build') -or
           $old.VersionInfo.CompanyName -ne 'Vũ Hà Sơn' -or
           $old.VersionInfo.OriginalFilename -ne 'S-Keys.exe'){throw}
        foreach($path in @($old.FullName,$release,$build,(Join-Path $base 'tmp'))){
            if((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Unexpected reparse point'}
        }
        Move-Item -LiteralPath $old.FullName -Destination $backup -ErrorAction Stop
        try {Copy-Item -LiteralPath $exe.FullName -Destination $target -ErrorAction Stop}
        catch {if(!(Test-Path -LiteralPath $target)){Copy-Item -LiteralPath $backup -Destination $target};throw}
        Write-Host "Old version preserved at $backup"
    }
    if((Get-SKeysDigest $target) -ne (Get-SKeysDigest $exe.FullName)){throw 'Published executable mismatch'}
    [IO.File]::WriteAllText($readme,$text,$encoding)
    Write-Host "S-Keys $Version -> $release\S-Keys.exe"
    Write-Host (Get-SKeysDigest "$release\S-Keys.exe")
} catch {
    [IO.File]::WriteAllText($verFile,$previous,$encoding)
    throw
}



