# VAY native toolchain

## Quick start

From PowerShell with MinGW-w64 GCC and G++ on PATH, use a fresh output directory.

```powershell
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
| [VayTorch](native/torch/vaytorch.vay) | VT01 classification, SGD, prediction |
| [Language training](native/torch/train-text.vay) | Causal attention, backpropagation, AdamW |
| [VayRetorch](native/torch/vayretorch.vay) | VLM1 and VLQ1 greedy byte generation |

[Model formats and limitations](native/torch/README.md) · [Verification](STATUS.md) · [Examples](examples/)

The earlier classifier and server benchmark numbers are historical. Accelerator training, general autograd and legacy checkpoint import are not available in this CPU implementation.
