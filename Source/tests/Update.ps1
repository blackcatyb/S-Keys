# Called by Build.ps1 with the same compiler, flags and test resources.
$fixtureDir=Join-Path $build 'restart-test'
New-Item -ItemType Directory -Path $fixtureDir -Force | Out-Null
if ((Get-Item -LiteralPath $fixtureDir).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Invalid restart fixture'}
$rc=[IO.File]::ReadAllText((Resolve-Path Source/resources.rc)).Replace('#include "version.h"',("#define SK_FILEVER 0,0,1,0"+[Environment]::NewLine+'#define SK_VERSION "0.0.1"'))
[IO.File]::WriteAllText("$build\old.rc",$rc,$encoding)
& "$tool\windres.exe" --codepage=65001 -I Source -O coff -i tmp/build/old.rc -o tmp/build/old.o
if($LASTEXITCODE){throw 'Update test resource compile failed'}
& "$tool\clang++.exe" @flags Source/tests/update.cpp tmp/build/resources.o -o "$fixtureDir\next.exe" @updateLibs -ladvapi32 -lole32 -luuid
if($LASTEXITCODE){throw 'Update test compile failed'}
& "$fixtureDir\next.exe"
if($LASTEXITCODE){throw 'Update protocol checks failed'}
& "$tool\clang++.exe" @flags -DSK_OLD_FIXTURE Source/tests/update.cpp tmp/build/old.o -o "$build\old-test.exe" @updateLibs -ladvapi32 -lole32 -luuid
if($LASTEXITCODE){throw 'Old fixture compile failed'}
$marker=Join-Path $fixtureDir 'success.txt'
$failure=Join-Path $fixtureDir 'fail.flag'
if(Test-Path -LiteralPath $marker){Remove-Item -LiteralPath $marker}
[IO.File]::WriteAllText($failure,'simulate start failure')
Copy-Item -LiteralPath "$build\old-test.exe" -Destination "$fixtureDir\fixture.exe" -Force
& "$fixtureDir\fixture.exe" --fail
if($LASTEXITCODE -or (Get-SKeysDigest "$fixtureDir\fixture.exe") -ne (Get-SKeysDigest "$build\old-test.exe")){throw 'Update rollback failed'}
Remove-Item -LiteralPath $failure
& "$fixtureDir\fixture.exe" --success
if($LASTEXITCODE){throw 'Update handover failed'}
for($i=0;$i -lt 100 -and !(Test-Path -LiteralPath $marker);$i++){Start-Sleep -Milliseconds 100}
if(!(Test-Path -LiteralPath $marker) -or (Get-SKeysDigest "$fixtureDir\fixture.exe") -ne (Get-SKeysDigest "$fixtureDir\next.exe")){throw 'Restarted executable mismatch'}
if(Get-ChildItem -LiteralPath $fixtureDir -Force -Filter '.S-Keys-*'){throw 'Stale staging files'}
Write-Host 'Restart, backup removal and rollback passed.'
