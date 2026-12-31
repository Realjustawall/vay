$ErrorActionPreference='Stop'
$test=Join-Path $env:TEMP ('VayPerf-'+[guid]::NewGuid())
New-Item -ItemType Directory $test | Out-Null
foreach($name in 'meridian','solstice','orbit'){
 $out=Join-Path $test "$name.exe"
 & "$env:TEMP/vay.exe" build "$PSScriptRoot/../../examples/$name.vay" $out
 if($LASTEXITCODE){throw 'Build failed'}
 & $out --bench | Out-String
 if($LASTEXITCODE){throw 'Benchmark failed'}
}
