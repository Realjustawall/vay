param([string]$Player,[string]$Out)
$ErrorActionPreference="Stop"
New-Item -ItemType Directory -Force $Out |Out-Null
Copy-Item "$PSScriptRoot/../../WEBP-LICENSE.txt" $Out
Copy-Item -LiteralPath $Player -Destination "$Out/VayFy.exe"
Copy-Item -LiteralPath (Join-Path (Split-Path $Player) 'covers.webp') -Destination "$Out/covers.webp"
python "$PSScriptRoot/export_icon.py" (Resolve-Path $Player).Path "$Out/VayFy.ico"
if($LASTEXITCODE){throw "Icon export failed"}
& "$env:windir/Microsoft.NET/Framework64/v4.0.30319/csc.exe" /nologo /target:winexe "/win32icon:$Out/VayFy.ico" "/resource:$Out/VayFy.exe,Player" "/resource:$Out/covers.webp,Artwork" "/resource:$Out/WEBP-LICENSE.txt,Notice" "/out:$Out/VayFySetup.exe" "$PSScriptRoot\MusicSetup.cs"
if($LASTEXITCODE){throw "Packaging failed"}
$test="$Out/verify-$([guid]::NewGuid()).exe"
& "$Out/VayFySetup.exe" --extract $test | Out-Null
if((Get-FileHash $test).Hash -ne (Get-FileHash $Player).Hash){throw "Payload mismatch"}
"Verified setup payload"

