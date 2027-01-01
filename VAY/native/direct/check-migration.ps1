param([Parameter(Mandatory)][string]$Tool)
$ErrorActionPreference='Stop'
$dir=Join-Path $env:TEMP ('vay-migration-'+[guid]::NewGuid())
New-Item -ItemType Directory $dir | Out-Null
$root=(Resolve-Path "$PSScriptRoot/../../..").Path
$tracked=@(git -C $root ls-files)
if ($LASTEXITCODE -or !$tracked.Count) {throw 'Cannot inspect source tree'}
$invalid=@($tracked | Where-Object { $_ -match '\.([cm]?jsx?|tsx?)$|(^|/)(package(-lock)?\.json|node_modules/)' })
if($invalid.Count){throw "Unexpected web sources: $invalid"}
$examples=@($tracked | Where-Object {$_ -match '^VAY/examples/[^/]+\.vay$'})
if($examples.Count -lt 25){throw 'Missing baseline examples'}
function Invoke-ToolCheck {
    $message=& $Tool @args 2>&1
    if($LASTEXITCODE){throw "$args -> $message"}
}
$failed=@()
foreach($example in $examples){
    $source=Join-Path $root $example
    $prefix=Join-Path $dir ([IO.Path]::GetFileNameWithoutExtension($example))
    try {
        Invoke-ToolCheck check $source
        foreach($format in 'pack','tokens'){
            $ext=if($format -eq 'pack'){'vnb'}else{'vnt'}
            Invoke-ToolCheck $format $source "$prefix.$ext"
            Invoke-ToolCheck unpack "$prefix.$ext" "$prefix.$ext.vay"
            if((Get-FileHash $source).Hash -ne (Get-FileHash "$prefix.$ext.vay").Hash){throw "Changed bytes in $format"}
        }
        Invoke-ToolCheck build $source "$prefix.exe"
        & "$prefix.exe" --smoke | Out-Null
        if($LASTEXITCODE){throw 'Runtime smoke failed'}
        Write-Output "PASS $example"
    } catch {
        $failed+="$example $_"
    }
}
$failed
if($failed.Count){throw "$($failed.Count) of $($examples.Count) examples failed. Do not publish."}
Write-Output 'Native example gate passed. Platform, storage, API and UI compatibility still require independent checks.'
