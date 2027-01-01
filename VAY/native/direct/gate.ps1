$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/../.."
try {
    & "$PSScriptRoot/build.ps1"
    & "$PSScriptRoot/test.ps1"
    $modules=Join-Path $env:TEMP ('compute-bin-'+[guid]::NewGuid())
    New-Item -ItemType Directory $modules | Out-Null
    Copy-Item "$env:TEMP/vay.exe" $modules
    foreach($module in 'train-text','vaytorch','vayretorch'){
        & "$modules/vay.exe" compute "$PSScriptRoot/../torch/$module.vay" "$modules/$module.exe"
        if($LASTEXITCODE){throw "Failed to build $module"}
    }
    & "$PSScriptRoot/test-compute.ps1" "$modules/vay.exe"
    python -B "$PSScriptRoot/../../../compat/test_migration.py" "$env:TEMP/vay.exe"
    if($LASTEXITCODE){throw 'Compatibility tests failed'}
    & "$PSScriptRoot/check-migration.ps1" "$env:TEMP/vay.exe"
} finally {
    Pop-Location
}
