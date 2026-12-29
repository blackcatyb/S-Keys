param([Parameter(Mandatory)][string]$File,[Parameter(Mandatory)][string]$Thumbprint)
$ErrorActionPreference='Stop'
# Use the Windows certificate store. No private key or passphrase belongs in the repository.
if($Thumbprint -notmatch '^[0-9a-fA-F]{40}$'){throw 'Invalid Windows certificate thumbprint'}
$cert=Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
    Where-Object { $_.Thumbprint -eq $Thumbprint -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date) -and $_.NotBefore -le (Get-Date) } |
    Select-Object -First 1
if(!$cert){throw 'The selected code-signing certificate is not available'}
if(!$env:SKEYS_TIMESTAMP_URL -or $env:SKEYS_TIMESTAMP_URL -notmatch '^https://'){throw 'Set an HTTPS timestamp service URL'}
$sdk=Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
$signTool=Get-ChildItem -Path "$sdk\*\x64\signtool.exe" -File |
    Sort-Object FullName -Descending | Select-Object -First 1
if(!$signTool -or (Get-AuthenticodeSignature -LiteralPath $signTool.FullName).Status -ne 'Valid'){throw 'A signed Windows SDK SignTool is required'}
& $signTool.FullName sign /sha1 $Thumbprint /fd SHA256 /tr $env:SKEYS_TIMESTAMP_URL /td SHA256 $File
if($LASTEXITCODE){throw 'SignTool failed'}
$verified=Get-AuthenticodeSignature -LiteralPath $File
if($verified.Status -ne 'Valid' -or !$verified.TimeStamperCertificate -or $verified.SignerCertificate.Thumbprint -ne $Thumbprint){throw 'Signature or timestamp verification failed'}
