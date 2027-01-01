$ErrorActionPreference='Stop'
$gcc=(Get-Command gcc.exe).Source.Replace('\','/')
$transport=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/../universal/http.c"
$jni=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/../universal/android/bridge.c"
$gtk=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/../universal/gtk.c"
$scene=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/scene.c"
$scene=$scene.Replace('/*effects*/',(Get-Content -Raw -Encoding utf8 "$PSScriptRoot/effects.inc"))
$widgets=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/widgets.inc"
$analytics=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/analytics.cpp"
$paint=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/paint.inc"
$analytics=$analytics.Replace("/*paint*/",$paint)
$surface=(Get-Content -Raw -Encoding utf8 "$PSScriptRoot/surface.cpp").Replace("/*paint*/",$paint)
$surface=$surface.Replace("/*numeric*/",(Get-Content -Raw -Encoding utf8 "$PSScriptRoot/numeric.inc"))
$reduce=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/reduce.c"
$art=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/art.cpp"
$audioNative=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/audio.inc"
$audioNative+=[Environment]::NewLine+(Get-Content -Raw -Encoding utf8 "$PSScriptRoot/library.inc")
$art=$art.Replace("/*audio*/",$audioNative)
$machine=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/../machine.c"
$ui=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/../windows/ui.c"
$dir=Join-Path $env:TEMP ('vay-cc-'+[guid]::NewGuid())
New-Item -ItemType Directory $dir | Out-Null
[IO.File]::WriteAllText("$dir/runtime.c", "#define VAY_OBJECT 1`n"+$machine+"`n"+$ui)
gcc -std=c11 -Os -c "$dir/runtime.c" -o "$dir/runtime.o"
if($LASTEXITCODE){throw 'Runtime object failed'}
$object=[IO.File]::ReadAllBytes("$dir/runtime.o")
[IO.File]::WriteAllText("$dir/runtime.h", 'static const unsigned char runtimeObject[]={'+($object -join ',')+'};')
gcc -std=c11 -Os -DVAY_STATIC_TEXT -c "$dir/runtime.c" -o "$dir/text.o"
if($LASTEXITCODE){throw 'Text runtime failed'}
$object=[IO.File]::ReadAllBytes("$dir/text.o")
[IO.File]::AppendAllText("$dir/runtime.h", 'static const unsigned char textObject[]={'+($object -join ',')+'};')
gcc -std=c11 -Os -DVAY_EVENTS_V1 -c "$dir/runtime.c" -o "$dir/events.o"
if($LASTEXITCODE){throw 'Event runtime failed'}
$object=[IO.File]::ReadAllBytes("$dir/events.o")
[IO.File]::AppendAllText("$dir/runtime.h", 'static const unsigned char eventObject[]={'+($object -join ',')+'};')
@("#define GCC_PATH L`"$gcc`"", 'static const char linuxHttp[]=R"VAY('+$transport+')VAY";','static const char jniBridge[]=R"VAY('+$jni+')VAY";','static const char gtkHost[]=R"VAY('+$gtk+')VAY";','static const char reduceCode[]=R"VAY('+$reduce+')VAY";','static const char surfaceRuntime[]=R"VAY('+$surface+')VAY";','static const char analyticsRuntime[]=R"VAY('+$analytics+')VAY";','static const char scene[]=R"VAY('+$scene+')VAY";','static const char widgetCode[]=R"VAY('+$widgets+')VAY";','static const char artRuntime[]=R"VAY('+$art+')VAY";','static const char machine[]=R"VAY('+$machine+')VAY";','static const char ui[]=R"VAY('+$ui+')VAY";') -join "`n" | Set-Content "$dir/templates.h" -Encoding utf8
# Build the GUI host once when building the toolchain.
gcc -std=c11 -Oz -flto -s -mwindows -I "$PSScriptRoot" -DVAY_IMAGE "$dir/runtime.c" "-Wl,--no-insert-timestamp" -o "$dir/host.exe" -lgdi32 -lcomdlg32 -lcomctl32 -lshell32
if($LASTEXITCODE){throw 'PE host failed'}
$object=[IO.File]::ReadAllBytes("$dir/host.exe")
[IO.File]::AppendAllText("$dir/runtime.h", 'static const unsigned char imageHost[]={'+($object -join ',')+'};')
$folder=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/folder.inc"
Add-Content "$dir/templates.h" ('static const char folderCode[]=R"VAY('+$folder+')VAY";')
$workspace=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/workspace.cpp"
$workspace=$workspace.Replace('/*media*/',(Get-Content -Raw "$PSScriptRoot/workspace_media.inc"))
$workspace=$workspace.Replace('/*board*/',(Get-Content -Raw "$PSScriptRoot/board.inc"))
$workspace=$workspace.Replace('/*storage*/',(Get-Content -Raw "$PSScriptRoot/storage.inc"))
$workspace=$workspace.Replace('/*records*/',(Get-Content -Raw "$PSScriptRoot/records.inc"))
Add-Content "$dir/templates.h" ('static const char workspaceRuntime[]=R"VAY('+$workspace+')VAY";')
$registry=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/registry.json"
Add-Content "$dir/templates.h" ('static const char legacyRegistry[]=R"VAY('+$registry+')VAY";')
$tasks=Get-Content -Raw -Encoding utf8 "$PSScriptRoot/tasks.c"
Add-Content "$dir/templates.h" ('static const char taskRuntime[]=R"VAY('+$tasks+')VAY";')
$compute=Get-Content -Raw "$PSScriptRoot/compute_runtime.h"
Add-Content "$dir/templates.h" ('static const char computeRuntime[]=R"VAY('+$compute+')VAY";')
g++ -I $dir -std=c++17 -Os -s -static -municode "$PSScriptRoot/compiler.cpp" -o "$env:TEMP/vay.exe"
if($LASTEXITCODE){throw 'Compilation failed'}
