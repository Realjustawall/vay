# Universal migration checkpoint 01

Experimental. No stable toolchain or installed application was replaced. Use the unchanged build command for normal builds. The reference commit is dbafd4a559926daa46388cfa5df354dc553b6402. To roll back, use the preserved compiler or a separate checkout of that commit. Do not reset a dirty workspace.

## Run from VAY on Windows

Use a fresh writable TEMP directory. Run native/direct/build.ps1 using GCC 16 x64. The compiler is written to TEMP. Copy the matching libwebpdecoder.a next to it when building WebP applications. Cross builds require VAY_ZIG set to an absolute, trusted Zig 0.14.1 executable path. Set both ZIG_GLOBAL_CACHE_DIR and ZIG_LOCAL_CACHE_DIR to disposable directories. Existing output paths are rejected.

~~~powershell
$cc = "$env:TEMP/vay.exe"
& $cc build-native examples/calculator.vay calc.exe windows-x64
& $cc build-native examples/calculator.vay calculator.so linux-x64
& $cc build-native examples/calculator.vay arm.so linux-arm64
& $cc build-native examples/calculator.vay probe.so android-arm64-abi-probe
& $cc build-native native/universal/sum.vay sum.elf linux-x64
python native/universal/verify.py $preservedCompiler $cc
wsl.exe -- python3 native/universal/verify_linux.py .
~~~

## Scope

The existing parser and RowIR remain authoritative. The strict build-native command rejects unknown targets and unsupported families. The new lowering emits straight-line per-event C blocks from checked slots, arithmetic operation IDs and numeric immediates. GCC supplies Windows machine code and linking. The unchanged Windows renderer hosts the generated event logic. Zig cc supplies cross compilation through LLVM and the native linker. This is an AOT backend using C as an intermediate representation. No new CPU instruction selector or complete typed SSA compiler is claimed.

The ELF form outputs are libraries, without a window, runtime input parser or application lifecycle. A caller provides writable aligned double storage, its actual slot count and a zero-based event row index. Query vay_slots_v1 and vay_rows_v1, then call vay_init_v1(double*, unsigned). Call vay_event_v1(double*, unsigned, unsigned, double) with parsed input or NaN for invalid text. Return values are 0 success, 1 bad storage, 2 invalid addition input, 3 invalid arithmetic inputs, 4 zero divisor, 5 overflow and 6 non-event. A failed arithmetic event leaves the destination intact. Pointer validity and synchronization are host responsibilities.

The only Linux executable family implemented here is single-worker little-endian i32 file sum, with a 4 GiB input ceiling. It uses static musl. Android uses the aarch64-linux-android target without libc imports. No Android NDK integration, deployment or Bionic validation yet. No ARM runtime test.

## Evidence and continuation

baseline.json pins source and artifact hashes. The local sibling universal/baseline folder contains reference files, the original request, the Windows compiler and release measurements. Studio had uncommitted changes, so its tracked-file snapshot is partial. The full VayFy release is preserved separately. capabilities.csv indexes all 180 specification sections at section granularity. Untested areas remain open.

windows.json records diagnostic equality for 30 direct frontend inputs. 14 already rejected files still fail. These are not successful builds. Eight form event traces matched. Median end-to-end build time increased from 203 to 1038 ms on one run. The experimental path rebuilds the host. No throughput improvement is claimed. The single frame comparison in evidence.json covers the default route only. It is not a general UI gate.

Next, isolate generated form logic from the Windows host and link it to a prebuilt versioned runtime object. Preserve row IDs across optimization. Repeat the eight differential traces and measure warm and cold builds separately. Audit the 14 frontend rejections against their original toolchains. Verify Linux and Android on real hosts before promotion. Keep Studio, Surface and VayFy on the stable backend pending interactive, rendering, data and performance gates.

