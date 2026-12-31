$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/../.."
try {
    & "$PSScriptRoot/build.ps1"
    & "$PSScriptRoot/test.ps1"
    $failed=@()
    npm.cmd test
    if($LASTEXITCODE){$failed+='repository'}
    node tests/browser.mjs
    if($LASTEXITCODE){$failed+='browser'}
    if($failed.Count){throw "Blocked gates: $($failed -join ', ')"}
} finally {
    Pop-Location
}
