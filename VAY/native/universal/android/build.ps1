param(
 [Parameter(Mandatory)] [string]$Compiler,
 [string]$Source, [string]$Out,
 [ValidateSet('doctor','new','build','pack','run','debug')] [string]$Action='build',
 [string]$Sdk, [string]$Jdk, [string]$Ndk, [string]$Zig,
 [ValidatePattern('^\d+\.\d+\.\d+$')] [string]$ToolsVersion,
 [ValidateSet('all','arm64-v8a','armeabi-v7a','x86','x86_64')] [string]$Abi='all',
 [ValidatePattern('^[a-zA-Z][a-zA-Z0-9_]*(\.[a-zA-Z][a-zA-Z0-9_]*)+$')] [string]$Package='dev.vay.form',
 [ValidateRange(26,99)] [int]$Api,
 [string]$Serial, [switch]$Release, [string]$Keystore, [string]$Alias
)
$ErrorActionPreference='Stop'
function Invoke-Stage($exe){ & $exe @args; if($LASTEXITCODE){throw "$exe returned $LASTEXITCODE"} }
function Find-Root($choices,$required){
 foreach($path in $choices){
  if(!$path){continue}
  $missing=@($required | Where-Object {!(Test-Path -LiteralPath "$path/$_")})
  if(!$missing.Count){return (Resolve-Path -LiteralPath $path).Path}
 }
}
function Get-Versions($path){
 Get-ChildItem -LiteralPath $path -Directory -ErrorAction SilentlyContinue |
  Where-Object Name -Match '^\d+\.\d+\.\d+$' |
  Sort-Object {[version]$_.Name} -Descending | Select-Object -ExpandProperty FullName
}
if($Action -ne 'doctor' -and (!$Out -or (Test-Path -LiteralPath $Out))){throw 'Choose a fresh output directory'}
if($Action -eq 'new'){
 $project=(New-Item -ItemType Directory -Path $Out).FullName
 [IO.File]::WriteAllLines("$project/main.vay",@('@A.T{"Invoice"}','Input{price=15,"Unit price"}','Input{qty=3,"Quantity"}','Let{total=0}','Show{total,"Total"}','On{"Calculate",total=price*qty}'))
 Write-Output "Created $project/main.vay"
 return
}
$Sdk=if($Sdk){Find-Root @($Sdk) 'platforms'}else{Find-Root @($env:ANDROID_HOME,$env:ANDROID_SDK_ROOT,"$env:LOCALAPPDATA/Android/Sdk",'E:/AndroidSDK') 'platforms'}
if(!$Sdk){throw 'Install Android SDK platforms and set -Sdk or ANDROID_HOME'}
if(!$Api){
 $Api=Get-ChildItem -LiteralPath "$Sdk/platforms" -Directory | ForEach-Object {
  if($_.Name -match '^android-(\d+)$' -and (Test-Path -LiteralPath "$($_.FullName)/android.jar")){[int]$Matches[1]}
 } | Where-Object {$_ -ge 26} | Sort-Object -Descending | Select-Object -First 1
}
$jar="$Sdk/platforms/android-$Api/android.jar"
if(!(Test-Path -LiteralPath $jar)){throw 'Install Android SDK platform API 26 or later or select -Api LEVEL'}
$versions=if($ToolsVersion){"$Sdk/build-tools/$ToolsVersion"}else{Get-Versions "$Sdk/build-tools"}
$tools=Find-Root $versions @('aapt.exe','zipalign.exe','lib/d8.jar','lib/apksigner.jar')
if(!$tools -or [version](Split-Path $tools -Leaf) -lt [version]'35.0.0'){throw 'Install complete SDK build-tools 35.0.0 or later'}
$choices=if($Jdk){$Jdk}else{
 $env:JAVA_HOME
 "$env:ProgramFiles/Android/Android Studio/jbr"
 'E:/androidstudio/jbr'
 $javac=Get-Command javac.exe -ErrorAction SilentlyContinue
 if($javac){Split-Path (Split-Path $javac.Source)}
}
$Jdk=Find-Root $choices @('bin/java.exe','bin/javac.exe','bin/jar.exe')
if(!$Jdk){throw 'Install JDK 17+ or select -Jdk DIR'}
$clangRel='toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'
if($Ndk){$Ndk=(Resolve-Path -LiteralPath $Ndk).Path}
elseif(!$Zig){
 $Ndk=Find-Root (@($env:ANDROID_NDK_HOME,$env:ANDROID_NDK_ROOT)+(Get-Versions "$Sdk/ndk")) $clangRel
}
if($Ndk){
 if(!(Test-Path -LiteralPath "$Ndk/$clangRel")){throw 'Incomplete Android NDK. Install the LLVM toolchain or specify -Ndk DIR'}
 Invoke-Stage "$Ndk/$clangRel" --version
}else{
 if(!$Zig){$Zig=$env:VAY_ZIG}
 if(!$Zig){$Zig=(Get-Command zig.exe -ErrorAction SilentlyContinue).Source}
 if(!$Zig){throw 'Install Android NDK side by side or set -Zig EXE for freestanding forms'}
 $Zig=(Resolve-Path -LiteralPath $Zig).Path
 Invoke-Stage $Zig version
}
Write-Output "SDK $Sdk API $Api | Tools $tools | JDK $Jdk | NDK $Ndk | Zig $Zig"
$adb="$Sdk/platform-tools/adb.exe"
if($Action -in 'doctor','run','debug'){
 if(!(Test-Path -LiteralPath $adb)){throw 'Install Android SDK platform-tools for adb'}
 $devices=Invoke-Stage $adb devices -l
 $devices | Write-Output
 if($Action -eq 'doctor'){return}
 $ready=@($devices | ForEach-Object {if($_ -match '^(\S+)\s+device\b'){$Matches[1]}})
 if(!$Serial -and $ready.Count -eq 1){$Serial=$ready[0]}
 if(!$Serial -or $Serial -cnotin $ready){throw 'Connect and authorize a device or emulator, then select -Serial DEVICE'}
 if([int](Invoke-Stage $adb -s $Serial shell getprop ro.build.version.sdk) -lt 26){throw 'Device requires API 26+'}
 if($Abi -ne 'all' -and $Abi -notin ((Invoke-Stage $adb -s $Serial shell getprop ro.product.cpu.abilist) -split ',')){throw 'ABI unavailable on device'}
}
if($Release){
 if($Action -eq 'debug'){throw 'Cannot debug a release package'}
 if(!$Keystore -or !$Alias -or !$env:VAY_STORE_PASS -or !$env:VAY_KEY_PASS){throw 'Release requires -Keystore FILE -Alias NAME and VAY_STORE_PASS, VAY_KEY_PASS'}
 $credentials=@('--ks-key-alias',$Alias,'--ks-pass','env:VAY_STORE_PASS','--key-pass','env:VAY_KEY_PASS')
 $variant='release'
}else{
 if(!$Keystore){$Keystore="$env:USERPROFILE/.android/debug.keystore"}
 if(!(Test-Path -LiteralPath $Keystore)){throw 'Supply an Android debug keystore with -Keystore FILE. See README.md'}
 $credentials=@('--ks-key-alias','androiddebugkey','--ks-pass','pass:android','--key-pass','pass:android')
 $variant='debug'
}
$Keystore=(Resolve-Path -LiteralPath $Keystore).Path
$Compiler=(Resolve-Path -LiteralPath $Compiler).Path
$Source=(Resolve-Path -LiteralPath $Source).Path
$work=(New-Item -ItemType Directory -Path $Out).FullName
$abis=if($Abi -eq 'all'){@('arm64-v8a','x86_64','armeabi-v7a','x86')}else{$Abi.ToLowerInvariant()}
Push-Location $work
try{
 Invoke-Stage $Compiler build-native $Source "$work/form.c" android-jni-source
 $files=@()
 foreach($abi in $abis){
  $triples=@{'arm64-v8a'='aarch64';'x86_64'='x86_64';'armeabi-v7a'='armv7a';'x86'='i686'}
  $cpu=$triples[$abi]
  $lib="lib/$abi/libvayform.so"
  New-Item -Type Directory "lib/$abi"|Out-Null
  if($Ndk){
   $clang="$Ndk/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe"
   $target=if($cpu -eq 'armv7a'){'armv7a-linux-androideabi26'}else{"$cpu-linux-android26"}
   Invoke-Stage $clang "--target=$target" -shared -fPIC -Os '-Wl,-z,max-page-size=16384' form.c -o $lib
  }else{
   $arch=@{'arm64-v8a'='aarch64';'x86_64'='x86_64';'armeabi-v7a'='arm';'x86'='x86'}[$abi]
   $flags=@()
   if($abi -eq "armeabi-v7a"){$flags+="-mfloat-abi=softfp"}
   Invoke-Stage $Zig cc @flags -target "$arch-linux-android" -shared -fPIC -Os -ffreestanding -nostdlib -fno-stack-protector '-Wl,-z,defs' '-Wl,-z,max-page-size=16384' form.c -o $lib
  }
  $files+=$lib
 }
 New-Item -Type Directory classes|Out-Null
 $manifest=[xml](Get-Content -LiteralPath "$PSScriptRoot/AndroidManifest.xml" -Raw)
 $ns='http://schemas.android.com/apk/res/android'
 $manifest.manifest.SetAttribute('package',$Package)
 $manifest.manifest.application.activity.SetAttribute('name',$ns,'dev.vay.form.Form') | Out-Null
 $manifest.manifest.'uses-sdk'.SetAttribute('targetSdkVersion',$ns,[string]$Api) | Out-Null
 $manifest.manifest.application.SetAttribute('debuggable',$ns,($variant -eq 'debug').ToString().ToLowerInvariant()) | Out-Null
 $manifest.Save("$work/AndroidManifest.xml")
 Invoke-Stage "$tools/aapt.exe" package -f -M AndroidManifest.xml -I $jar -F raw.apk
 Invoke-Stage "$Jdk/bin/javac.exe" -encoding utf-8 -source 8 -target 8 -classpath $jar -d classes "$PSScriptRoot/Core.java" "$PSScriptRoot/Form.java"
 Invoke-Stage "$Jdk/bin/jar.exe" cf form.jar -C classes .
 Invoke-Stage "$Jdk/bin/java.exe" -cp "$tools/lib/d8.jar" com.android.tools.r8.D8 --min-api 26 --lib $jar form.jar
 Invoke-Stage "$tools/aapt.exe" add raw.apk classes.dex @files
 Invoke-Stage "$tools/zipalign.exe" -P 16 -f 4 raw.apk aligned.apk
 $signer="$tools/lib/apksigner.jar"
 Invoke-Stage "$Jdk/bin/java.exe" -jar $signer sign --ks $Keystore @credentials --out pending.apk aligned.apk
 Invoke-Stage "$Jdk/bin/java.exe" -jar $signer verify --verbose pending.apk
 Invoke-Stage "$tools/zipalign.exe" -c -P 16 4 pending.apk
 Add-Type -AssemblyName System.IO.Compression.FileSystem
 $zip=[IO.Compression.ZipFile]::OpenRead("$work/pending.apk")
 try{
  foreach($item in @('AndroidManifest.xml','classes.dex')+$files){
   if(!$zip.GetEntry($item).Length){throw "Missing APK entry $item"}
  }
  foreach($arch in $abis){
   $reader=[IO.BinaryReader]::new($zip.GetEntry("lib/$arch/libvayform.so").Open())
   try{
    $header=$reader.ReadBytes(20)
    $machine=@{'arm64-v8a'=183;'x86_64'=62;'armeabi-v7a'=40;'x86'=3}[$arch]
    if([BitConverter]::ToUInt32($header,0) -ne 0x464C457F -or [BitConverter]::ToUInt16($header,18) -ne $machine){throw "Wrong ELF for $arch"}
   }finally{$reader.Dispose()}
  }
 }finally{$zip.Dispose()}
 $apk="form-$variant.apk"
 Rename-Item -LiteralPath pending.apk -NewName $apk
 Write-Output "Verified $work/$apk"
 if($Action -in 'run','debug'){
  Invoke-Stage $adb -s $Serial install -r $apk
  $flags=@()
  if($Action -eq 'debug'){$flags=@('-D')}
  Invoke-Stage $adb -s $Serial shell am start @flags -n "$Package/dev.vay.form.Form"
 }
}finally{Pop-Location}
