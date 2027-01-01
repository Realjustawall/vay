param([Parameter(Mandatory)][string]$Tool)
$ErrorActionPreference='Stop'
$out=Join-Path $env:TEMP ('compute-'+[guid]::NewGuid())
New-Item -ItemType Directory $out | Out-Null
function Invoke-CheckedVay {
    & $Tool @args
    if($LASTEXITCODE){throw "VAY failed: $args"}
}
[IO.File]::WriteAllText("$out/corpus",('abcde'*500))
foreach($run in 1,2){
    $loss=@(Invoke-CheckedVay torch text "$out/corpus" "$out/$run.vlm" 40 2 16 20 4)
    if($loss.Count -ne 20 -or !([double]$loss[-1] -lt [double]$loss[0])){throw 'Loss did not fall'}
}
if((Get-FileHash "$out/1.vlm").Hash -ne (Get-FileHash "$out/2.vlm").Hash){throw 'Seed mismatch'}
Invoke-CheckedVay torch text "$out/corpus" "$out/a.vlm" 40 2 16 7 4 "$out/a.state" | Out-Null
Invoke-CheckedVay torch text "$out/corpus" "$out/b.vlm" 40 2 16 13 4 "$out/b.state" "$out/a.state" | Out-Null
if((Get-FileHash "$out/1.vlm").Hash -ne (Get-FileHash "$out/b.vlm").Hash){throw 'Resume mismatch'}
& $Tool torch text "$out/corpus" "$out/bad.vlm" 40 2 16 1 8 "$out/bad.state" "$out/a.state"
if(!$LASTEXITCODE){throw 'Batch mismatch accepted'}
[IO.File]::WriteAllText("$out/changed",('12345'*500))
& $Tool torch text "$out/changed" "$out/rejected.vlm" 40 2 16 1 4 "$out/rejected.state" "$out/a.state"
if(!$LASTEXITCODE -or (Test-Path "$out/rejected.vlm")){throw 'Different corpus accepted'}
$result=Invoke-CheckedVay retorch "$out/1.vlm" abc 24
if($result.Length -ne 24){throw 'Context rollover failed'}
& $Tool torch text "$out/corpus" "$out/bad.vlm" 13 1 8 1 1
if(!$LASTEXITCODE){throw 'Invalid head width accepted'}
& $Tool retorch "$out/corpus" abc 1
if(!$LASTEXITCODE){throw 'Invalid model accepted'}
$writer=[IO.BinaryWriter]::new([IO.File]::Create("$out/train"))
try {
    $writer.Write(4)
    $writer.Write(1)
    foreach($x in -1,-2,1,2){$writer.Write([single]$x)}
    foreach($y in 0,0,1,1){$writer.Write($y)}
} finally { $writer.Dispose() }
[IO.File]::WriteAllBytes("$out/test",[IO.File]::ReadAllBytes("$out/train")[0..23])
Invoke-CheckedVay torch train "$out/train" "$out/model" 2 3 5 0.1
Invoke-CheckedVay torch predict "$out/test" "$out/model" "$out/labels"
if([BitConverter]::ToString([IO.File]::ReadAllBytes("$out/labels")) -ne '00-00-00-00-00-00-00-00-01-00-00-00-01-00-00-00'){throw 'Wrong labels'}
$first=Invoke-CheckedVay retorch "$out/1.vlm" abc 12 0.7 8 42
$second=Invoke-CheckedVay retorch "$out/1.vlm" abc 12 0.7 8 42
if(($first -join ',') -ne ($second -join ',')){throw 'Seeded generation differs'}
$single=Invoke-CheckedVay retorch "$out/1.vlm" abc 12
$lines=@('abc','abc') | & $Tool retorch "$out/1.vlm" - 12
if($LASTEXITCODE -or $lines.Count -ne 2 -or $lines[0] -ne $single -or $lines[1] -ne $single){throw 'Persistent prompts diverged'}
& $Tool retorch "$out/1.vlm" abc 12 1 257
if(!$LASTEXITCODE){throw 'Invalid top-k accepted'}
"Compute passed in $out"
