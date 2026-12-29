# Run explicitly on an interactive desktop. Uses only new test windows.
param([ValidateSet('Word','Excel','Chrome')][string[]]$Applications=@('Word','Excel','Chrome'))
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$env:TMP=$env:TEMP=(Resolve-Path 'tmp/build').Path
$tools=(Resolve-Path 'tmp/llvm-mingw-20261215-ucrt-x86_64/bin').Path
$env:PATH=$tools+';'+$env:PATH
& "$tools\windres.exe" --codepage=65001 -I Source -O coff -i Source/resources.rc -o tmp/build/live-resources.o
if($LASTEXITCODE){throw "Resources failed"}
& "$tools\clang++.exe" -std=c++17 -municode -O2 -Wall -Wextra -Werror -static Source/tests/live.cpp tmp/build/live-resources.o -o tmp/build/live.exe -loleacc -lcomctl32 -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -luuid -ladvapi32 -lcomdlg32 -luxtheme -lgdiplus -lwinhttp -lbcrypt -lwintrust -lcrypt32 -lversion
if($LASTEXITCODE){throw "Compile failed"}
$failed=@()
$total=0
foreach($app in $Applications){
    $cases=@('speed','hotkeys','learn','common','auto','autoTypo','autoUndo','autoSkip','spell','keys','double','undo','escape')
    if($app -eq 'Chrome'){$cases+=@('browser','omnibox','search')}
    if($app -eq 'Word'){$cases+=@('review','stale')}
    if($app -eq 'Excel'){$cases+=@('formula','number','f2')}
    foreach($caseName in $cases){
        $total++
        Write-Host "Testing $app $caseName"
        powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\hosts.ps1" -HostName $app -Case $caseName
        if($LASTEXITCODE){$failed+="$app $caseName ($LASTEXITCODE)"}
    }
}
Write-Host "$($total-$failed.Count)/$total passed"
if($failed.Count){throw ($failed -join ', ')}
