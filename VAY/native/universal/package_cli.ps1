param([Parameter(Mandatory)][string]$Compiler,[Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$files='AndroidManifest.xml','Core.java','Form.java','build.ps1'
$tool=Get-Item -LiteralPath $Compiler
$hostFiles=foreach($name in $files){Get-Item -LiteralPath "$PSScriptRoot/android/$name"}
$dest=New-Item -ItemType Directory -Path $Destination
$android=New-Item -ItemType Directory -Path "$($dest.FullName)/android"
[IO.File]::Copy($tool.FullName,"$($dest.FullName)/vay.exe",$false)
foreach($item in $hostFiles){[IO.File]::Copy($item.FullName,"$($android.FullName)/$($item.Name)",$false)}
$hashes=foreach($name in (@('vay.exe')+@($files|ForEach-Object {"android/$_"}))){
    (Get-FileHash -LiteralPath "$($dest.FullName)/$name").Hash.ToLowerInvariant()+"  $name"
}
$hashes|Set-Content -Encoding ascii -LiteralPath "$($dest.FullName)/SHA256SUMS"
