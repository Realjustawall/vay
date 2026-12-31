param($Sdk="E:/AndroidSDK",$Jdk="E:/androidstudio/jbr",$Out="$env:TEMP/AndroidMusic")
$ErrorActionPreference="Stop"
$tools="$Sdk/build-tools/37.0.0"
$jar="$Sdk/platforms/android-35/android.jar"
$env:JAVA_HOME=$Jdk
$env:Path="$Jdk/bin;$env:Path"
function Invoke-BuildStep($exe){ & $exe @args; if($LASTEXITCODE){throw "$exe failed"} }
$work="$Out/$([guid]::NewGuid())"
New-Item -ItemType Directory "$work/classes" -Force | Out-Null
Push-Location $work
try {
 Invoke-BuildStep "$tools/aapt.exe" package -f -M "$PSScriptRoot/AndroidManifest.xml" -S "$PSScriptRoot/res" -I $jar -F raw.apk
 Invoke-BuildStep "$Jdk/bin/javac.exe" -encoding utf-8 -source 8 -target 8 -classpath $jar -d classes "$PSScriptRoot/Music.java"
 Invoke-BuildStep "$Jdk/bin/jar.exe" cf music.jar -C classes .
 Invoke-BuildStep "$Jdk/bin/java.exe" -cp "$tools/lib/d8.jar" com.android.tools.r8.D8 --min-api 26 --lib $jar music.jar
 Invoke-BuildStep "$tools/aapt.exe" add raw.apk classes.dex
 Invoke-BuildStep "$tools/zipalign.exe" -p 4 raw.apk aligned.apk
 Invoke-BuildStep "$Jdk/bin/java.exe" -jar "$tools/lib/apksigner.jar" sign --ks "$env:USERPROFILE/.android/debug.keystore" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out "$Out/VayMusic-debug.apk" aligned.apk
 Invoke-BuildStep "$Jdk/bin/java.exe" -jar "$tools/lib/apksigner.jar" verify --verbose "$Out/VayMusic-debug.apk"
} finally { Pop-Location }
