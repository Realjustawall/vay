param([string]$Player,[string]$Out)
$ErrorActionPreference="Stop"
New-Item -ItemType Directory -Force $Out |Out-Null
Copy-Item -LiteralPath $Player -Destination "$Out/VayMusic.exe"
Add-Type -AssemblyName System.Drawing
$icon=[Drawing.Icon]::ExtractAssociatedIcon((Resolve-Path $Player).Path)
$file=[IO.File]::Create("$Out/Music.ico")
try{$icon.Save($file)}finally{$file.Dispose();$icon.Dispose()}
& "$env:windir/Microsoft.NET/Framework64/v4.0.30319/csc.exe" /nologo /target:winexe "/win32icon:$Out/Music.ico" "/resource:$Out/VayMusic.exe,Player" "/out:$Out/VayMusicSetup.exe" "$PSScriptRoot\MusicSetup.cs"
if($LASTEXITCODE){throw "Packaging failed"}
$test="$Out/verify-$([guid]::NewGuid()).exe"
& "$Out/VayMusicSetup.exe" --extract $test | Out-Null
if((Get-FileHash $test).Hash -ne (Get-FileHash $Player).Hash){throw "Payload mismatch"}
"Verified setup payload"

