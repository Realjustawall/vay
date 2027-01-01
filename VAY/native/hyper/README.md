# Hypercore 01 • experimental

This checkpoint starts at 7e7104d. [Protocol](protocol.json), [raw runs](evidence), [open requirements](gates.csv), [checksums](SHA256SUMS). Gate IDs identify lines and sentences from the 176-section request by digest. The earlier 141 objectives remain open. Digest indexing does not certify acceptance.

## Use

Verify preview.zip and extract into a new directory. Keep compiler-generated owner files private. The form example ships as Windows executable, source and Linux x64 shared library. The library was stripped of debug paths after benchmarking and retested. For a fresh toolchain, run native/direct/build.ps1 from VAY on x64 Windows with MinGW GCC 16.1 and an isolated TEMP directory. Then run native/universal/package_cli.ps1 with the compiler path and a new destination. GCC is required to build the compiler and prelink the host. The old assisted paths embed the local GCC path. Android needs the [SDK and build tools](../universal/android/README.md).

    vay build-native form.vay first.exe windows-pe-x64
    vay rebuild-pe form.vay workspace.exe
    vay rebuild-pe form.vay workspace.exe
    workspace.exe --smoke
    vay plan-memory ranges.txt

Direct Windows forms accept VAY, VNT1 and VNB1. The compiler emits Win64 scalar arithmetic leaf functions and read-only form records into a prelinked GUI host. Small payloads reuse zero padding in separate sections. Larger ones receive new RX and R sections. No external tool runs during these form builds. The host provides input, range checks, UI, imports and relocations. This is a hybrid with compiled arithmetic and a row dispatcher, without a general native linker, custom resources or source-level debug records. Canvas, VayFy, reducers and other platforms use existing paths.

The first command refuses existing output. The second reserves a dedicated output with an adjacent .vay-owner receipt. Rebuilds reparse the entire single source, regenerate the deterministic image and compare every byte. They repair modified files at this reserved path, including unrelated replacements, so use a trusted dedicated build directory. Receipts contain absolute paths and are local bookkeeping only. Locking serializes writers and staging keeps failed builds from replacing the last good output. No multi-file dependency cache, daemon or protection from hostile concurrent file changes.

## Windows results

Run python native/hyper/verify.py OLD_COMPILER NEW_COMPILER from VAY. The baseline is the pinned previous preview. Each trial uses fresh processes with randomized order, including startup and validation. First call excluded, 30 paired samples, uncontrolled OS caching, thermal and power state. Paired medians and 5000 bootstrap resamples are in report.json. The old backend refused unchanged output, so its numbers are fresh builds only. Raw pass1 through pass3 show variability. The last clean direct medians were 8.03 and 8.08 ms versus 172.30 and 159.23 ms assisted. Unchanged medians were 7.42 and 6.98 ms with p95 of 20.31 and 9.94 ms. Sub-5 ms and consistent sub-10 ms remain open. Next profile process startup and file operations separately.

Calculator grew from 20992 to 21504 bytes. Counter stayed 20992. Compiler size grew from 642048 to 678400. A single post-interaction form sample showed 3694592 private bytes direct versus 1515520 assisted. Prior snapshots varied widely. No size or RAM victory. Repeat across processes and isolate loader and heap costs before choosing defaults.

Run native/universal/verify.py with the original baseline compiler, candidate and optional windows-pe-x64. Both paths passed 32 traces, 30 diagnostic comparisons and 64 invalid register checks. Fourteen existing programs remain unsupported. verify_codec.py passed 17 sources. verify_named.py, verify_debug.py and android/verify_cli.py passed, including four-ABI and single-ABI packaging. No new emulator or physical Android run. For ui_check.py supply the compiler and an isolated node_modules containing react and react-dom 19.2.4. It uses Python psutil and Edge headless only for the React reference. Both Windows forms and React returned matching values for 24 cases. No rendering speed or visual parity claim. Token counts on the previous four arithmetic tasks reproduced at 39 compact versus 124 or 125 named, below 80% savings.

## Four-language numerical experiment

The [Blood source](https://github.com/anomalyco/blood/tree/d82c18f9d677845cc3be17436471a3d912a89277) is MIT licensed and includes a self-hosting compiler, native backend, linker, libraries and applications. The tree reported 9237 files. A connection reset interrupted git clone and the source archive. Git blob checks verified 4608 files including all 2569 under compiler. This is not a full checkout or parity audit. The [official binary](https://github.com/anomalyco/blood/releases/tag/v0.0.30) is a distinct release. Its verified digest, size and revision are in reference.json. A fresh blood new sample emitted 32 IR shards. Windows linking failed with missing Windows SDK and MSVC libraries including kernel32.lib and vcruntime.lib. No equivalent end-to-end Blood rebuild comparison, complete rewrite or deployment win.

Reproduce from VAY with native/hyper/quad.ps1 -Work NEW_EXTERNAL_PATH -Compiler VAY_EXE -Blood BLOOD_EXE -Zig ZIG_EXE. Use Zig 0.14.1, objcopy, Linux x64 WSL2 with rustc 1.75.0, Python and Blood 0.0.30. The original Rust run used an isolated Ubuntu toolchain with explicit sysroot. The harness renames the generated Blood entry symbol and links all emitted LLVM shards to a common C driver. No Blood source or binaries are redistributed. The Linux test compares a Blood export with dynamically loaded C, VAY and Rust functions through the same indirect caller. Blood requires non-null storage. Every timed operation has a valid buffer. Per implementation, 10201 products and invalid value, length, row and overflow checks precede timing. Each trial includes 1048576 triples of two writes and a multiply, checked against an independent sum. Startup and linking excluded. No cross-language RAM comparison.

First run quad1.csv showed VAY 4.797 ms versus Blood 4.242. Coalesced input rows, likely-valid storage guards, optimized Linux x64 code generation and leaf frame omission reduced VAY to 4.214 ms in quad.csv. The compiler switch also affects stack walking. The intermediate kernels files use a different three-language loader and are separate evidence. For matched.csv add -fomit-frame-pointer and "-Wl,-z,max-page-size=16384" to the C reference compilation in quad.ps1. Run summarize.py quad1.csv quad.csv matched.csv. The final medians were VAY 4.256 ms, Blood 4.456, C 5.827 and Rust 4.756. Relative paired improvement over Blood had 95% interval 1.03–4.96%, below the 5% floor. C timings changed substantially across runs. The trial order was randomized within one process. Placement, compiler flags, clock variation and lack of independent process trials limit inference. Repeat with pinned clocks and equal loading strategies. No overall speed ranking follows.

## Memory experiment

ranges.txt begins with budget and alignment in bytes. Remaining triples specify start, exclusive completion and size. Example

    512 256
    0 4 256
    0 2 244
    2 4 64
    4 5 512

The planner aligns requests, expires finished intervals, merges gaps and chooses best fit. Its estimated arena is 512 bytes. Include asynchronous consumers when specifying completion. Run memory.py and gpu_probe.py with the compiler. The former checks 4480 simulated steps. The latter requires the NVIDIA driver and exercises a real RTX 4050 Laptop, driver 610.62, using eight synthetic 4 MiB buffers with full readback verification. Dedicated versus reused requests were 32 versus 8 MiB. device.json measures fill and synchronization only. Median 0.637 versus 0.623 ms, p95 1.043 versus 1.250 ms. Physical residency and end-to-end inference remain unverified.

All four ExactFit gates remain untested. The device reported 6438780928 bytes total and 5326766080 available. Neither a 6 GiB nor 8 GiB resident baseline fits that observed budget. No 2, 4 or 8 GiB comparison hardware, verified reference model, quality, TTFT, decode, host spill or full lifetime telemetry. Never infer model fit from this synthetic test. No existing caches or user files were removed.
