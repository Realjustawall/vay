$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/../.."
try {
    & "$PSScriptRoot/build.ps1"
    & "$PSScriptRoot/test.ps1"
} finally {
    Pop-Location
}
