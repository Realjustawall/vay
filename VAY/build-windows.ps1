$ErrorActionPreference='Stop'
$qa=$env:TEMP
if(!(Test-Path "$qa/libwebp/.git")){
 git clone --depth 1 -b v1.6.0 https://github.com/webmproject/libwebp.git "$qa/libwebp"
}
if((git -C "$qa/libwebp" rev-parse HEAD) -ne '4fa21912338357f89e4fd51cf2368325b59e9bd9'){throw 'Unexpected decoder revision'}
cmake -S "$qa/libwebp" -B "$qa/decoder" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=MinSizeRel -DWEBP_BUILD_ANIM_UTILS=OFF -DWEBP_BUILD_CWEBP=OFF -DWEBP_BUILD_DWEBP=OFF -DWEBP_BUILD_EXTRAS=OFF -DWEBP_ENABLE_SIMD=OFF -DWEBP_USE_THREAD=OFF -DBUILD_SHARED_LIBS=OFF |Select-Object -Last 2
cmake --build "$qa/decoder" --target webpdecoder -j 6|Select-Object -Last 3
if($LASTEXITCODE){throw 'Decoder build failed'}
Copy-Item "$qa/decoder/libwebpdecoder.a" $qa
& ./native/direct/build.ps1
$target=Join-Path $qa 'portable'
New-Item -ItemType Directory $target|Out-Null
Copy-Item examples/covers.webp,WEBP-LICENSE.txt $target
$old=$env:VAY_EXTERNAL_ATLAS
try{
 $env:VAY_EXTERNAL_ATLAS='1'
 & "$qa/vay.exe" build examples/music.vay "$target/VayFy.exe"
 if($LASTEXITCODE){throw 'Player build failed'}
}finally{$env:VAY_EXTERNAL_ATLAS=$old}
& ./native/direct/package-music.ps1 -Player "$target/VayFy.exe" -Out "$qa/package"
