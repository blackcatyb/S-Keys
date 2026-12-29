# Only runs inside a private non-input desktop on a fresh GitHub-hosted Windows VM.
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:SK_TEST_RUNNER -ne 'github-hosted' -or $env:GITHUB_REPOSITORY -ne 'blackcatyb/S-Keys'){
    throw 'Never run this test on a user workstation'
}
Set-Location (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$build=(Resolve-Path 'tmp/build').Path
& "$build\isolated.exe" check
if($LASTEXITCODE){throw 'No isolated test desktop'}
if(Test-Path -LiteralPath 'HKCU:\Software\S-Keys'){throw 'Existing S-Keys profile. Aborting.'}
$root=Join-Path $build 'upgrade'
if(Test-Path -LiteralPath $root){throw 'Test workspace in use'}
$settings=(New-Item -ItemType Directory -Path "$root\settings" -Force).FullName
$target=Join-Path $root 'S-Keys.exe'
$repo='https://github.com/blackcatyb/S-Keys'
$version=[regex]::Match((Get-Content Source/version.h -Raw),'SK_VERSION "([0-9.]+)"').Groups[1].Value
$previous=Get-ChildItem docs/releases -Filter 'v*.md' | Where-Object {
    $_.BaseName -match '^v\d+\.\d+\.\d+$' -and [version]$_.BaseName.Substring(1) -lt [version]$version
} | Sort-Object { [version]$_.BaseName.Substring(1) } -Descending | Select-Object -First 1
if(!$previous){throw 'No preceding release'}
$from=$previous.BaseName
function Read-ReleaseHash([string]$tag){
    $notes=Get-Content -LiteralPath "docs/releases/$tag.md" -Raw
    if($notes -notmatch '(?m)^SHA-256 +([A-Fa-f0-9]{64})\r?$'){throw 'No pinned release digest'}
    return $Matches[1].ToLowerInvariant()
}
$oldHash=Read-ReleaseHash $from
$newHash=Read-ReleaseHash "v$version"
curl.exe -fsSL --retry 3 --max-time 120 "$repo/releases/download/$from/S-Keys.exe" -o "$target"
if($LASTEXITCODE -or (Get-FileHash -LiteralPath $target).Hash -ne $oldHash){throw 'Prior release checksum mismatch'}
if((Get-Item -LiteralPath $target).VersionInfo.FileVersion -ne $from.Substring(1)){throw 'Prior release version mismatch'}
Write-Host "Source release $from SHA256 $oldHash"
Write-Host "Expected target v$version SHA256 $newHash"
$tool=Join-Path (Get-Location).Path 'tmp\llvm-mingw-20261215-ucrt-x86_64\bin'
& "$tool\clang++.exe" -std=c++17 -O1 -Wall -Wextra -Werror -static -s Source/tests/upgrade.cpp -o "$build\upgrade-test.exe" -luser32 -ladvapi32 -lbcrypt -lwinhttp -lole32 -luuid
if($LASTEXITCODE){throw 'Could not compile upgrade test'}
# No desktop, real user profile or registry values are reused. The runner is discarded after this job.
& "$build\upgrade-test.exe" $from.Substring(1) $oldHash $newHash
if($LASTEXITCODE){throw "Published upgrade test failed ($LASTEXITCODE)"}
if((Get-FileHash -LiteralPath $target).Hash -ne $oldHash){throw 'Restored EXE differs from the original release'}
Write-Host "PASS $from -> v$version -> $from. Both EXE files and the sample settings match."
& "$tool\clang++.exe" -std=c++17 -O1 -Wall -Wextra -Werror -static -s Source/tests/transfer.cpp -o "$build\range-test.exe" -luser32 -ladvapi32 -lbcrypt -lwinhttp -lole32 -luuid
if($LASTEXITCODE){throw 'Could not compile range test'}
& "$build\range-test.exe" "v$version" $newHash
if($LASTEXITCODE){throw "Resuming a real release download failed ($LASTEXITCODE)"}
