<div align="center">
  <img src=".github/vay-banner.webp" width="100%" alt="VAY wordmark and angular lime-green emblem on a black grid" />

  <p><strong>A programming language and compiler for building interactive apps.</strong></p>
  <p>Windows · Linux · Android</p>

  <p>
    <a href="#quick-start"><img alt="Quick start" src="https://img.shields.io/badge/Quick%20start-CBFF28?style=for-the-badge"></a>
    <a href="VAY/spec/grammar.md"><img alt="Language reference" src="https://img.shields.io/badge/Language%20reference-252B35?style=for-the-badge"></a>
    <a href="VAY/examples/"><img alt="Examples" src="https://img.shields.io/badge/Examples-252B35?style=for-the-badge"></a>
    <a href="README-fa.md"><img alt="Persian README" src="https://img.shields.io/badge/Persian%20README-252B35?style=for-the-badge"></a>
  </p>

</div>

## Quick start

From PowerShell with MinGW-w64 GCC and G++ on PATH, use a fresh output directory.

```powershell
cd VAY
./build-compute.ps1
./bin/vay.exe check examples/counter.vay
./bin/vay.exe build examples/counter.vay counter.exe
./native/direct/test-compute.ps1 ./bin/vay.exe
```

## Native compiler

The direct compiler builds Windows applications. Linux and Android support depends on the application and target. The previous web toolchain has been retired on this branch. Legacy examples and specifications can describe features that have no direct equivalent. The music example also requires the WebP decoder archive beside the compiler (see build-windows.ps1).

## VAY Compute

Compute is a separate source grammar starting with `Compute`. Use `vay compute program.vay program.exe` to compile functions, scalar expressions, loops and checked float buffers through the C++ backend. It does not use the application opcode or model-token formats.

| Module | CPU implementation |
| --- | --- |
| [VayTorch](VAY/native/torch/vaytorch.vay) | VT01 classification, SGD, prediction |
| [Language training](VAY/native/torch/train-text.vay) | Causal attention, backpropagation, AdamW |
| [VayRetorch](VAY/native/torch/vayretorch.vay) | VLM1 and VLQ1 greedy byte generation |

[Model formats and limitations](VAY/native/torch/README.md) · [Verification](VAY/STATUS.md) · [Examples](VAY/examples/)

The earlier classifier and server benchmark numbers are historical. Accelerator training, general autograd and legacy checkpoint import are not available in this CPU implementation.
