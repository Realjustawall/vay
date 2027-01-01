param([string]$OutputDirectory = "$PSScriptRoot/bin")
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a new output directory.' }
$old = $env:TEMP
try {
    $env:TEMP = (New-Item -ItemType Directory -Path $OutputDirectory).FullName
    & "$PSScriptRoot/native/direct/build.ps1"
    foreach ($module in 'vaytorch','vayretorch','train-text') {
        & "$env:TEMP/vay.exe" compute "$PSScriptRoot/native/torch/$module.vay" "$env:TEMP/$module.exe"
        if ($LASTEXITCODE) { throw "Failed to compile $module" }
    }
} finally { $env:TEMP = $old }
