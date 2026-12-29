# Open the clean three-font test fixture in MicroStation V8i first.
# This test only reads the active model. It does not open, edit or save a DGN.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Path, [switch]$MixedEncoding)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
if ([IntPtr]::Size -ne 4) { throw 'Use 32-bit Windows PowerShell with MicroStation V8i.' }
$expected = (Resolve-Path -LiteralPath $Path).Path
$app = [Runtime.InteropServices.Marshal]::GetActiveObject('MicroStationDGN.Application')
$doc = $app.ActiveDesignFile
if ($doc.FullName -ine $expected -or [IO.Path]::GetExtension($expected) -ine '.dgn') { throw 'Unexpected DGN.' }
$fonts = @('Arial', 'Times New Roman', 'Tahoma')
$phrase = 'bổ sung hồ sơ địa chính'
if ($MixedEncoding) {
    $fonts = @('.VnArial', 'Arial', '.VnCourier New')
    $phrase = 'địa chính bổ sung hồ sơ'
}
$criteria = New-Object -ComObject MicroStationDGN.ElementScanCriteria
$scan = $app.ActiveModelReference.Scan($criteria)
$rows = @(
    while ($scan.MoveNext()) {
        $element = $scan.Current
        if (!$element.IsGraphical) { continue }
        if (!$element.IsTextElement) { throw 'Unexpected graphical element.' }
        $text = $element.AsTextElement
        $font = $text.TextStyle.Font
        $wanted = $phrase
        if ($MixedEncoding -and $font.Name.StartsWith('.Vn')) { $wanted = '®Þa chÝnh bæ sung hå s¬' }
        if (-not [string]::Equals([string]$text.Text, $wanted, [StringComparison]::Ordinal)) { throw 'Encoded text mismatch.' }
        if ($font.Type -ne 2) { throw 'Expected TrueType.' }
        [pscustomobject]@{ Font = $font.Name; Text = $text.Text; ElementType = $element.Type; FontType = $font.Type }
    }
)
if ($rows.Count -ne $fonts.Count -or (Compare-Object -ReferenceObject $fonts -DifferenceObject $rows.Font -CaseSensitive)) {
    throw 'Expected one text element in each of the three fonts.'
}
[pscustomobject]@{ Application = $app.Version; Model = $app.ActiveModelReference.Name; Elements = $rows } | ConvertTo-Json -Depth 3
