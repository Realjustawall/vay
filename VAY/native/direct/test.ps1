$ErrorActionPreference='Stop'
$tool=Join-Path $env:TEMP 'vay.exe'
$examples=Join-Path $PSScriptRoot '../../examples'
$test=Join-Path $env:TEMP ('VayGraphics-'+[guid]::NewGuid())
New-Item -ItemType Directory $test | Out-Null
$native=(Get-Content -Raw "$examples/targets.json"|ConvertFrom-Json).win64Only
$cases=@('counter','calculator','hello','ui-components','solstice','orbit')+@($native|ForEach-Object {[IO.Path]::GetFileNameWithoutExtension($_)})
foreach($name in $cases){
 $out=Join-Path $test "$name.exe"
 & $tool build "$examples/$name.vay" $out
 if($LASTEXITCODE){throw "$name compile failed"}
 & $out --smoke | Out-String
 if($LASTEXITCODE){throw "$name smoke failed"}
 $imports=objdump -p $out | Select-String 'DLL Name'
 if(!$imports -or $imports -match 'node|chrome|mshtml|webview|electron|jscript'){throw "Unexpected imports for $name"}
 "$name $((Get-Item $out).Length) bytes"
}
foreach($bad in '@A.Cn{}Ge{}','@A.Cn{}Bx{"div","a"}','@A.Cn{}Ui{"progress","a","b","150"}','@A.Cn{}Th{99,1,1,1}','@A.Cn{}Ui{"swatch","test","Test","bad"}','@A.Cn{}Ui{"slider","a","Test","101"}'){
 Set-Content "$test/bad.vay" $bad -Encoding ascii
 & $tool check "$test/bad.vay"
 if(!$LASTEXITCODE){throw 'Unexpected acceptance'}
}
$prefix='@A.Cn{}Ui{"dashboard","app","Team","#107799"}Ui{"kpi","k","Count","count"}Ui{"ledger","l","Orders","sum"}'
foreach($row in 'Ui{"sample","k","X","0|Group|5"}','Ui{"sample","r","X","30|Group|9"}','Ui{"sample","r","X","0|Group|-1"}','Ui{"sample","r","X","0||1"}'){
 Set-Content "$test/invalid.vay" ($prefix+$row) -Encoding ascii
 & $tool diagnose "$test/invalid.vay"
 if(!$LASTEXITCODE){throw 'Invalid data accepted'}
}
python "$PSScriptRoot/verify_core.py" $tool
if($LASTEXITCODE){throw 'Core differential verification failed'}
python "$PSScriptRoot/verify_surface.py" $tool
if($LASTEXITCODE){throw 'Surface verification failed'}
python "$PSScriptRoot/surface_lab.py" $tool "$test/surface-lab"
if($LASTEXITCODE){throw 'Surface 2 feature lab failed'}
python "$PSScriptRoot/verify_defaults.py" $tool
if($LASTEXITCODE){throw 'Visual defaults verification failed'}
python "$PSScriptRoot/verify_hypercore.py" $tool "$test/hypercore.json"
if($LASTEXITCODE){throw 'Native numerical verification failed'}
python "$PSScriptRoot/verify_infinity.py" $tool
if($LASTEXITCODE){throw 'Infinity geometry failed'}
"Passed: $test"
