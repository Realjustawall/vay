# Native Form checkpoint

Experimental, based on 2b6729a8d23e38f81778a4cc2b7fbe4efd1152a7. Retain the stable installation. The [tracker](tracking.csv) indexes 141 objectives. Unverified means no acceptance result in this change. See [coverage](coverage.csv).

## Install and reproduce

Verify preview.zip against SHA256SUMS and extract into a fresh folder. Check the remaining hashes. Windows x64. The compiler embeds C:\ProgramData\mingw64\mingw64\bin\gcc.exe. For other GCC paths rebuild from VAY with MinGW on PATH and TEMP set to an isolated directory.

    ./native/direct/build.ps1
    ./native/universal/package_cli.ps1 "$env:TEMP/vay.exe" "$env:TEMP/cli"
    $v="$env:TEMP/cli/vay.exe"
    & $v analyze native/universal/form.vay
    & $v tokens native/universal/form.vay form.vnt
    & $v pack form.vnt form.vnb
    & $v unpack form.vnb recovered.vay
    & $v build-debug form.vnb debug.exe
    "0 12","1 3","2 0","watch","reset","quit" | ./debug.exe
    & $v android doctor
    & $v android build form.vnb apk -Package dev.vay.qaform
    & $v build-native form.vnb form.so linux-x64

See [Android requirements](../android/README.md). Linux cross-compilation needs Zig. The APK is debug signed. The SO is an event module. No Node, browser or WebView is needed here. The legacy JavaScript toolchain still exists for other workflows.

## Contract

@A.Form{total=price*quantity} creates two numeric inputs, zero-initialized result, Calculate and a result display. Use three distinct ASCII identifiers up to 64 bytes and one of + - * /. Form must come first. Rows 0 and 1 write inputs, 2 calculates and 3 is display only. Division by zero returns 4 without changing the result. Generated rows share the instruction byte offset. The debug console accepts an event ID and finite number within +/-9007199254740991 separated by a space, or watch, reset, quit. JSON lines report row, byte, status and slots. No breakpoints or DAP.

Both codecs preserve UTF-8 bytes including BOM and newlines. IDs 0..255 denote bytes. Run vay vocabulary for dictionary IDs from 256. Encoding uses longest match. VNT1 uses one ASCII space before each unsigned decimal number, no final newline. VNB1 stores two little-endian uint32 fields followed by literal bytes or FF and a dictionary index. Both headers contain decoded byte length and FNV-1a 32 checksum for accidental damage only. Decoded limit 4 MiB. Extensions .vnt and .vnb select decoding. Legacy .vayb is separate. Decoded text passes the direct parser. Conversion omits external assets and requires new output paths. Keep assets alongside the new source when building.

## Evidence

Run the Python scripts in native/universal from VAY with the compiler path. verify.py also needs the original baseline as its first argument. verify_form_linux.py accepts the generated SO on Linux. core_bench.py takes the previous and current compiler paths.

* [Codec](codec.json) covers 17 accepted sources including music and Persian text. 14 old examples remain unsupported.
* [Regression](results.json) compares 30 diagnostic outcomes, 32 event traces and 64 invalid register cases. verify_debug.py covers all three formats. Linux x64 ran 10201 products and rejected 10201 writes to a display row. Device execution and UI parity are open.
* [Benchmark](bench.json) alternates build order on calculator.vay for 12 iterations. First samples excluded. Filesystem cache uncontrolled. Warm median 223.46 to 207.25 ms, p95 349.26 to 232.40 ms. With 11 warm samples both high percentiles are maxima. Output 20992 bytes. Compiler grew from 624128 to 642048 bytes. Speed and RAM targets remain open.
* [Token test](../tokens/README.md) covers four arithmetic kernels only. Compact forms used 39 tokens versus 124 or 125 explicit VAY tokens. The 80 percent target and end-to-end costs remain open.
* Cleanup dry run found four compiler staging directories totaling 1135768 bytes of intermediate files in this isolated run. No deletions. Other workspace caches and rollback distributions remain intact.
