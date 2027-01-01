# Native token benchmark

From the VAY directory on Windows x64, use a Python environment with
`tiktoken==0.12.0`, GCC and G++ on PATH and a native VAY compiler with
named and compact Form syntax and the android-jni-source target.

```
python native/universal/tokens/benchmark.py path/to/vay.exe rerun.json
```

The first run may fetch encoding data through tiktoken. Set TIKTOKEN_CACHE_DIR
to reuse those files offline. Omitting the output path refreshes results.json.
That file includes full counted sources, requirement texts, tool versions,
compiler SHA-256, per-task counts and summaries. LF line endings and the
final newline count. Both encodings use the same sources.

## Scope

The four tasks each calculate one numeric result from two bounded inputs.
Every implementation uses the same grid of ten values per operand, excluding
zero divisors. This yields 390 comparisons per language against Python's
arithmetic operators. The script fails on any compilation failure, event
error, missing output or differing result. It compiles the native compiler's
generated JNI C locally and exercises the underlying event ABI. This does
not test Android packaging, ART, graphical output or UI parity.

The counted unit is authored kernel source. VAY pays for a required form
and event wrapper even though only the numeric result is tested. C and
C++ share the same function syntax here, compiled independently. Python
uses a function with floating point arguments. All test drivers, compiler
outputs and adapters are excluded. These inputs require no handling of
invalid values. No framework imports or package configuration are required
by the counted kernels.

| Encoding | VAY (Form) | VAY named | C | C++ | Python |
| --- | ---: | ---: | ---: | ---: | ---: |
| cl100k_base | 39 | 124 | 64 | 64 | 49 |
| o200k_base | 39 | 125 | 64 | 64 | 49 |

VAY uses the compact Form shorthand. VAY named spells out Input, Let
and On. Both run through the same native harness. The compiler supplies
the implicit fields and calculation action. The compact version uses
68.55% and 68.80% fewer source tokens than explicit VAY on the two
encodings. Against C and C++ it saves 39.06%, and against Python 20.41%.

Reduction is 100 times (1 minus compact VAY count divided by baseline count).
Aggregate uses summed counts. Median, best and worst use per-task reductions.
Negative values mean VAY required more tokens. This sample misses the 80%
target. The largest reduction here is against explicit VAY syntax.

The requirement strings are fixed task descriptions. No model was invoked
by this benchmark. End-to-end generation, API context, retries, diagnostics
and other unmeasured costs remain null. This narrow arithmetic sample cannot
establish overall language efficiency. Broader application workloads and
additional baseline languages remain unmeasured.
