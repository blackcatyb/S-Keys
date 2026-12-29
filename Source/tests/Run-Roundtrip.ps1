# Non-interactive integration test. New in-memory documents, no keyboard events, no existing files.
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$env:TMP=$env:TEMP=(Resolve-Path 'tmp/build').Path
$tools=(Resolve-Path 'tmp/llvm-mingw-20261215-ucrt-x86_64/bin').Path
$env:PATH=$tools+';'+$env:PATH
& "$tools\windres.exe" --codepage=65001 -I Source -O coff -i Source/resources.rc -o tmp/build/check-resources.o
if($LASTEXITCODE){throw "Resources"}
& "$tools\clang++.exe" -std=c++17 -O2 -Wall -Wextra -Werror -static Source/tests/roundtrip.cpp tmp/build/check-resources.o -o tmp/build/roundtrip.exe -ladvapi32
if($LASTEXITCODE){throw 'Compile'}
& .\tmp\build\roundtrip.exe
if($LASTEXITCODE){throw 'Space or undo mismatch'}
$rows=@(Get-Content -LiteralPath 'tmp/build/roundtrip.tsv' -Encoding UTF8)
if($rows.Count -ne 5000){throw 'Missing cases'}
$values=[object[,]]::new($rows.Count,3)
for($i=0;$i -lt $rows.Count;$i++){
    $fields=$rows[$i].Split([char]9)
    if($fields.Length -ne 3 -or $fields[0] -cne $fields[2]){throw 'Malformed input'}
    for($j=0;$j -lt 3;$j++){ $values[$i,$j]=$fields[$j] }
}
$book=$null
$xl=New-Object -ComObject Excel.Application
if($xl.Workbooks.Count -ne 0 -or $xl.Visible){throw 'Not a new Excel instance'}
try{
    $book=$xl.Workbooks.Add()
    $sheet=$book.Worksheets.Item(1)
    $sheet.Range('D1').Formula='=ABS(-2)'
    $sheet.Range('D2').Value2=1205
    $sheet.Range('D3').NumberFormat='@'
    $sheet.Range('D3').Value2='12/3'
    $area=$sheet.Range(("A1:C"+$rows.Count))
    $area.NumberFormat='@'
    $area.Value2=$values
    $read=$area.Value2
    for($i=0;$i -lt $rows.Count;$i++){
        for($j=0;$j -lt 3;$j++){
            if($read[($i+1),($j+1)] -cne $values[$i,$j]){throw "Excel mismatch $i $j"}
        }
    }
    if($sheet.Range('D1').Formula -ne '=ABS(-2)' -or $sheet.Range('D1').Value2 -ne 2 -or $sheet.Range('D2').Value2 -ne 1205 -or $sheet.Range('D3').Value2 -cne '12/3'){throw 'Adjacent cells'}
    Write-Host 'Excel COM 15000/15000 values, adjacent formula/number/text preserved.'
}finally{
    if($null -ne $book){$book.Close($false)}
    if($xl.Workbooks.Count -eq 0){$xl.Quit()}
}
$doc=$null
$word=New-Object -ComObject Word.Application
if($word.Documents.Count -ne 0 -or $word.Visible){throw 'Not a new Word instance'}
try{
    $doc=$word.Documents.Add()
    $body=$rows -join [char]13
    $doc.Content.Text=$body
    if($doc.Content.Text.TrimEnd([char]13) -cne $body){throw 'Word mismatch'}
    Write-Host 'Word COM 5000/5000 lines including tabs and spaces.'
}finally{
    if($null -ne $doc){$doc.Close(0)}
    if($word.Documents.Count -eq 0){$word.Quit()}
}
