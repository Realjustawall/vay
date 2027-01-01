# Run on Windows with WSL2. Supply a fresh work directory OUTSIDE any Git checkout.
param([Parameter(Mandatory)][string]$Work,[Parameter(Mandatory)][string]$Compiler,
      [Parameter(Mandatory)][string]$Blood,[Parameter(Mandatory)][string]$Zig,
      [string]$Rust='rustc')
$ErrorActionPreference='Stop'
function Invoke-CheckedTool($exe){ & $exe @args; if($LASTEXITCODE){throw "$exe failed"} }
$Work=(New-Item -ItemType Directory $Work).FullName
$Compiler=(Resolve-Path $Compiler).Path
$Blood=(Resolve-Path $Blood).Path
$Zig=(Resolve-Path $Zig).Path
$env:VAY_ZIG=$Zig
$env:BLOOD_CACHE_DIR="$Work/cache"
$env:BLOOD_TOOLCHAIN='local'
Copy-Item "$PSScriptRoot/arith" "$Work/arith" -Recurse
Push-Location "$Work/arith"
try{
 Invoke-CheckedTool $Blood --db "$Work/db" build arith.main --target x86_64-unknown-linux-gnu --release --emit ir -o linux
 $entry=Get-Item linux/0004-entry.ll
 Invoke-CheckedTool $Zig cc -target x86_64-linux-gnu -O3 -ffunction-sections -Wno-override-module -c $entry.FullName -o "$Work/entry.o"
 Invoke-CheckedTool objcopy --redefine-sym main=blood_original_main "$Work/entry.o" "$Work/entry-renamed.o"
 $irs=(Get-ChildItem linux/*.ll -Exclude 0004-entry.ll).FullName+@("$Work/entry-renamed.o")
 Invoke-CheckedTool $Zig cc -target x86_64-linux-gnu -O3 -Wno-override-module -ffunction-sections "-Wl,--gc-sections" -D__wrap_main=main "$PSScriptRoot/quad.c" "$PSScriptRoot/driver.c" @irs -ldl -lpthread -lm -o "$Work/quad"
 Set-Location $Work
 Invoke-CheckedTool $Compiler build-native "$PSScriptRoot/../universal/form.vay" vay.so linux-x64
 Invoke-CheckedTool $Zig cc -target x86_64-linux-musl -O3 -nostdlib -ffreestanding -fno-stack-protector -fPIC -shared "-Wl,-z,defs" "$PSScriptRoot/reference.c" -o c.so
 Copy-Item "$PSScriptRoot/reference.rs" $Work
 Invoke-CheckedTool wsl.exe --exec $Rust --crate-type lib --emit obj -C opt-level=3 -C panic=abort -C relocation-model=pic reference.rs -o rust.o
 Invoke-CheckedTool $Zig cc -target x86_64-linux-musl -nostdlib -shared "-Wl,-z,defs" rust.o -o rust.so
 Invoke-CheckedTool wsl.exe --exec ./quad | Set-Content -Encoding ascii quad.csv
 Invoke-CheckedTool python -B "$PSScriptRoot/summarize.py" quad.csv
}finally{Pop-Location}
