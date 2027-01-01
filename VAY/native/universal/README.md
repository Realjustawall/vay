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

## Phase 2 checkpoint

This supersedes the Phase 1 scope below. Stable build stays the default. The compiler still uses C lowering and external native toolchains. Surface and VayFy use the compatibility path. The form host now links a prebuilt event object. No backend promotion.

### Windows

Run verify.py with the preserved and new compiler as above. It compares 30 diagnostic statuses (14 pre-existing failures), eight fixed traces and 24 seeded programs and rejects 64 bad register references. See phase2.json for the measured subsets. The first calculator builds were 231.63, 1126.15 and 252.09 ms for stable, phase 1 and phase 2. Five interleaved warm runs each had medians 222.67, 1181.42 and 288 ms. These are process timings without OS cache flushing. Next profile subprocess startup and linking. Compiler speed parity remains open.

VayFy comparisons used visual.py with preserved and candidate directories and a fresh output folder. The reference PNGs remain local. Seven matching frames cannot certify all controls, DPI or animation. A separate 300-file clean scan, search, likes, navigation and shuffle test passed after a prior title check missed its 300 ms deadline. Reusing a populated history changes the expected count. Memory samples are from the compatibility path with a fixture library. CPU samples are brief. GPU memory and full installed dependency accounting are unmeasured.

### Linux

- Build native/universal/parallel.vay with linux-x64, linux-arm64 and linux-x86 into sum-ARCH.elf. File reductions use static musl, pread, bounded worker buffers and 1–16 workers. Run parallel.py under Linux with the output directory and directory containing qemu-i386 and qemu-aarch64.
- For native/universal/http.vay set VAY_CURL_ROOT to a trusted directory with libcurl.so and usr/include/x86_64-linux-gnu/curl headers. Build linux-x64 and run verify_http.py with the resulting ELF. This streaming reduction uses libcurl multi. General async APIs and TLS validation remain open.
- For forms set VAY_GTK_LIB to a trusted linker directory with libgtk-3.so, libglib-2.0.so and libgobject-2.0.so. Use build-native examples/calculator.vay calculator.elf linux-gtk-x64. Run under an isolated display with xvfb-run -a ./calculator.elf --ui-test. The test replaces clipboard contents. Check 18, 12, 45, 5 and exit code zero. Use python3 native/universal/package_gtk.py calculator.elf vay-calculator 0.1 calc.deb for a local unsigned package. Only extraction and execution tested. Wayland, accelerated rendering, native audio and general Surface support remain open.

### Android and Studio

Run native/universal/android/build.ps1 -Compiler $cc -Source examples/calculator.vay -Out $freshOutput with ANDROID_HOME, JAVA_HOME and VAY_ZIG configured. Pass -Ndk for an Android NDK toolchain. Only the Zig route was built here. Keep signing material out of version control. This APK uses Android widgets and JNI. GPU surfaces, media services, AAB and physical hardware remain open.

Studio migration/universal-01 commit 5f58297 in the separate Studio repository supports Shift+Build or Ctrl+Shift+B. Place the trusted experimental executable as vay-experimental.exe alongside the pinned stable compiler. Regular builds use the stable compiler. Worker tests checked four output types. Android JNI source and the ARM64 probe do not install an APK. Studio deployment and native debugging are pending. Commit 07c0f77 adds VAY Perfect search entries and skill guidance.

### Android execution

Use a dedicated unlocked portrait emulator with soft navigation keys. The tested API 26 x86 AOSP image used hw.mainKeys=no, 480 x 800 at 160 dpi and explicit emulator arguments -ports 5556,5557. With -port alone the guest booted without an ADB transport here. The first hardware key configuration also produced a SystemUI exception. Wait for sys.boot_completed=1 and the user to unlock. Install the calculator APK built from examples/calculator.vay on this test instance only.

~~~powershell
adb -s emulator-5556 install -r "$freshOutput/form-debug.apk"
python native/universal/android/verify_device.py emulator-5556
~~~

The test force-stops the sample application, uses real accessibility bounds, taps and text input, rotates to landscape and restores rotation settings. It checks four results, error strings and retained state. This exercises the x86 JNI library and Android widgets only. No physical device, ARM Android execution, AAB, NDK path, GPU surface or media session has been certified.

Next implement an independent ARM64 run using a trusted NDK build, repeat the UI test and add process death and recreation coverage. Continue Linux Wayland, audio and Surface parity before promoting any target.

## Phase 1 scope (historical)

The existing parser and RowIR remain authoritative. The strict build-native command rejects unknown targets and unsupported families. The new lowering emits straight-line per-event C blocks from checked slots, arithmetic operation IDs and numeric immediates. GCC supplies Windows machine code and linking. The unchanged Windows renderer hosts the generated event logic. Zig cc supplies cross compilation through LLVM and the native linker. This is an AOT backend using C as an intermediate representation. No new CPU instruction selector or complete typed SSA compiler is claimed.

The ELF form outputs are libraries, without a window, runtime input parser or application lifecycle. A caller provides writable aligned double storage, its actual slot count and a zero-based event row index. Query vay_slots_v1 and vay_rows_v1, then call vay_init_v1(double*, unsigned). Call vay_event_v1(double*, unsigned, unsigned, double) with parsed input or NaN for invalid text. Return values are 0 success, 1 bad storage, 2 invalid addition input, 3 invalid arithmetic inputs, 4 zero divisor, 5 overflow and 6 non-event. A failed arithmetic event leaves the destination intact. Pointer validity and synchronization are host responsibilities.

The only Linux executable family implemented here is single-worker little-endian i32 file sum, with a 4 GiB input ceiling. It uses static musl. Android uses the aarch64-linux-android target without libc imports. No Android NDK integration, deployment or Bionic validation yet. No ARM runtime test.

## Evidence and continuation

baseline.json pins source and artifact hashes. The local sibling universal/baseline folder contains reference files, the original request, the Windows compiler and release measurements. Studio had uncommitted changes, so its tracked-file snapshot is partial. The full VayFy release is preserved separately. capabilities.csv indexes all 180 specification sections at section granularity. Untested areas remain open.

windows.json records diagnostic equality for 30 direct frontend inputs. 14 already rejected files still fail. These are not successful builds. Eight form event traces matched. Median end-to-end build time increased from 203 to 1038 ms on one run. The experimental path rebuilds the host. No throughput improvement is claimed. The single frame comparison in evidence.json covers the default route only. It is not a general UI gate.

Next, isolate generated form logic from the Windows host and link it to a prebuilt versioned runtime object. Preserve row IDs across optimization. Repeat the eight differential traces and measure warm and cold builds separately. Audit the 14 frontend rejections against their original toolchains. Verify Linux and Android on real hosts before promotion. Keep Studio, Surface and VayFy on the stable backend pending interactive, rendering, data and performance gates.


See the [native Form checkpoint](checkpoint/README.md) for VNT1, VNB1, event debugging, Android CLI and benchmark evidence.

[Hypercore preview](../hyper/README.md) covers direct Windows forms, memory planning and comparative measurements.
