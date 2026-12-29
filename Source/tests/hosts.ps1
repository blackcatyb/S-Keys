param([ValidateSet('Word','Excel','Chrome','Edge')][string]$HostName='Word',[ValidateSet('fontABC','fontVNI','fontVNIBack','fontUnicode','clipboard','google','search','browser','omnibox','mixedW','sentence','speed','learn','common','hotkeys','auto','autoTypo','autoUndo','autoSkip','spell','keys','double','undo','escape','f2','formula','number','review','stale')][string]$Case='spell')
[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
$face=@{fontABC='.VnArial';fontVNI='VNI-Times';fontVNIBack='VNI-Times';fontUnicode='Arial'}[$Case]
$expected=@{sentence='tôi cần gửi file cho bạn please send me a car now thắt nơ bánh tét ứng dụng bổ sung nơ nơ now now web wweb';mixedW='web web web www website windows tiếng việt nước now test office excel hello world this is a test ứng dụng ư w bổ sung web wweb office test aw uw';fontABC='bæ xung';fontVNI='boå xung';fontVNIBack='b';fontUnicode='bổ xung';clipboard='bổ xung';speed='bổ sung ';learn='nghiệp nghiệp nghiệp nghiệp ';common='cảm ơn ';hotkeys='';auto='bổ sung ';autoTypo='trí tuệ ';autoUndo='bổ xung';autoSkip='bổ xung ';spell='bổ sung';keys='trí tuệ';double='trí tuệ';undo='trí yuệ';escape='trí yuệ'}
$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$tag='SKeysQA'+([guid]::NewGuid().ToString('N').Substring(0,12))
$binary=(Resolve-Path 'tmp/build/live.exe').Path
$doc=$null
$app=$null
$owned=$false
$rc=1
try{
 switch ($HostName) {
 'Word'{
    $app=New-Object -ComObject Word.Application
    if($app.Documents.Count -ne 0){throw 'Not a fresh Word instance'}
    $owned=$true
    $doc=$app.Documents.Add()
    $doc.ActiveWindow.Caption=$tag
    if($Case -in @('review','stale')){$doc.Content.Text=@('Đề nghị bổ xung hồ sơ.','Xin chia sẽ thông tin.','Số 123/QĐ-UBND và https://example.org.') -join [char]13;$doc.Words.Item(1).Bold=1
       $doc.Sections.Item(1).Headers.Item(1).Range.Text='Hồ xơ địa chính'
    }
    $app.Visible=$true
    $doc.Activate()
    $app.Activate()
    $app.Selection.SetRange(0,0)
    if($face){$app.Selection.Font.Name=$face; Write-Host "Word configured font=$($app.Selection.Font.Name)"}
    & $binary $HostName $tag $Case
    $rc=$LASTEXITCODE
    $result=$doc.Content.Text.TrimEnd([char]13)
    if(!$rc -and $Case -eq 'stale' -and $result -cnotlike 'Mới Đề nghị bổ xung hồ sơ.*'){throw 'Stale range modified'}
    if(!$rc -and $Case -eq 'review'){
       $want=@('Đề nghị bổ sung hồ sơ.','Xin chia sẻ thông tin.','Số 123/QĐ-UBND và https://example.org.') -join [char]13
       if($result -cne $want -or !$doc.Words.Item(1).Bold -or $doc.Sections.Item(1).Headers.Item(1).Range.Text.TrimEnd([char]13) -cne 'Hồ sơ địa chính'){throw 'Word review text or formatting mismatch'}
    }
    if(!$rc -and $expected.ContainsKey($Case) -and $expected[$Case] -ne $result){$rc=30}
    if($result.Length -lt 256) { Write-Host "Word: [$result]" }
 }
 'Excel'{
    $app=New-Object -ComObject Excel.Application
    if($app.Workbooks.Count -ne 0){throw 'Not a fresh Excel instance'}
    $owned=$true
    $doc=$app.Workbooks.Add()
    $app.Visible=$true
    $app.ActiveWindow.Caption=$tag
    $sh=$doc.Worksheets.Item(1)
    $sh.Range('B1').Formula='=SUM(1,2)'
    $sh.Range('C1').NumberFormat='@'
    $sh.Range('C1').Value2='12/3'
    if($Case -eq 'f2'){$sh.Range('A1').Formula='=ABS(-2)'}
    if($face){$sh.Range('A1').Font.Name=$face; Write-Host "Excel configured font=$($sh.Range('A1').Font.Name)"}
    $sh.Range('A1').Select()|Out-Null
    & $binary $HostName $tag $Case
    $rc=$LASTEXITCODE
    Start-Sleep -Milliseconds 300
    $result=[string]$sh.Range('A1').Value2
    Write-Host "Excel A1=[$result], B1=$($sh.Range('B1').Formula) C1=$($sh.Range('C1').Value2)"
    if(!$rc -and $expected.ContainsKey($Case) -and $expected[$Case] -ne $result){$rc=31}
    if(!$rc -and $Case -eq 'number' -and $result -ne '1205'){throw 'Number changed'}
    if(!$rc -and $Case -eq 'formula' -and ($sh.Range('A1').Formula -ne '=ABS(-2)' -or $result -ne '2')){throw 'Formula changed'}
    if($Case -eq 'f2' -and $sh.Range('A1').Formula -ne '=ABS(-2)'){throw 'F2 edit changed'}
    if($sh.Range('B1').Formula -ne '=SUM(1,2)' -or $sh.Range('C1').Value2 -ne '12/3'){throw 'Non-target cell changed'}
 }
 {$_ -in @('Chrome','Edge')}{
    $browser=if($HostName -eq 'Edge'){(Get-Item 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe').FullName}
             else{(Get-Item 'C:\Program Files\Google\Chrome\Application\chrome.exe').FullName}
    $profileName=$HostName.ToLowerInvariant()+'-fixture'
    $dir=(Resolve-Path 'tmp\build').Path
    $html=Join-Path $dir "$tag.html"
    $template=if($Case -eq 'google'){'google.html'}elseif($Case -eq 'search'){'search.html'}else{'chrome.html'}
    $fixture=[IO.File]::ReadAllText((Join-Path $PSScriptRoot $template)).Replace('SKTOKEN',$tag)
    [IO.File]::WriteAllText($html,$fixture,[Text.Encoding]::UTF8)
    $uri=[uri]::new($html)
    $arguments=@("--user-data-dir=""$dir\$profileName""",'--no-first-run','--no-default-browser-check','--disable-background-networking','--host-resolver-rules="MAP * ~NOTFOUND"')
    # Online test is opt-in. Use a separate empty profile and never submit a search.
    if($Case -eq 'google'){
        $arguments=@("--user-data-dir=""$dir\$tag-profile""",'--no-first-run','--no-default-browser-check','--disable-background-networking')
    }
    if($Case -in @('google','search','browser','omnibox','mixedW','sentence')){$arguments+=@('--new-window',"""$($uri.AbsoluteUri)""")}else{$arguments+="--app=""$($uri.AbsoluteUri)"""}
    $proc=Start-Process -FilePath $browser -ArgumentList $arguments -WindowStyle Hidden -PassThru
    & $binary $HostName $tag $Case
    $rc=$LASTEXITCODE
 }
 }
}finally{
 if($null -ne $doc){if($HostName -eq 'Word'){$doc.Close(0)}else{$doc.Close($false)}}
 if($owned -and $app){
   if(($HostName -eq 'Word' -and $app.Documents.Count -eq 0) -or ($HostName -eq 'Excel' -and $app.Workbooks.Count -eq 0)){$app.Quit()}
 }
}
exit $rc

