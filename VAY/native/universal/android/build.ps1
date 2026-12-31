param(
 [Parameter(Mandatory)] [string]$Compiler,
 [Parameter(Mandatory)] [string]$Source,
 [Parameter(Mandatory)] [string]$Out,
 [string]$Sdk=$env:ANDROID_HOME,
 [string]$Jdk=$env:JAVA_HOME,
 [string]$Ndk=$env:ANDROID_NDK_HOME,
 [string]$Zig=$env:VAY_ZIG,
 [string]$ToolsVersion="37.0.0"
)
$ErrorActionPreference="Stop"
$tools="$Sdk/build-tools/$ToolsVersion"
$jar="$Sdk/platforms/android-35/android.jar"
$Compiler=(Resolve-Path $Compiler).Path
$Source=(Resolve-Path $Source).Path
if(Test-Path $Out){throw 'Choose a fresh output directory'}
$work=(New-Item -ItemType Directory -Path $Out).FullName
function Invoke-Stage($exe){ & $exe @args; if($LASTEXITCODE){throw "$exe returned $LASTEXITCODE"} }
Push-Location $work
try{
 Invoke-Stage $Compiler build-native $Source "$work/form.c" android-jni-source
 $files=@()
 foreach($abi in @('arm64-v8a','x86_64','armeabi-v7a','x86')){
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
 Invoke-Stage "$tools/aapt.exe" package -f -M "$PSScriptRoot/AndroidManifest.xml" -I $jar -F raw.apk
 Invoke-Stage "$Jdk/bin/javac.exe" -encoding utf-8 -source 8 -target 8 -classpath $jar -d classes "$PSScriptRoot/Core.java" "$PSScriptRoot/Form.java"
 Invoke-Stage "$Jdk/bin/jar.exe" cf form.jar -C classes .
 Invoke-Stage "$Jdk/bin/java.exe" -cp "$tools/lib/d8.jar" com.android.tools.r8.D8 --min-api 26 --lib $jar form.jar
 Invoke-Stage "$tools/aapt.exe" add raw.apk classes.dex @files
 Invoke-Stage "$tools/zipalign.exe" -P 16 -f 4 raw.apk aligned.apk
 $signer="$tools/lib/apksigner.jar"
 Invoke-Stage "$Jdk/bin/java.exe" -jar $signer sign --ks "$env:USERPROFILE/.android/debug.keystore" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out form-debug.apk aligned.apk
 Invoke-Stage "$Jdk/bin/java.exe" -jar $signer verify --verbose form-debug.apk
}finally{Pop-Location}

