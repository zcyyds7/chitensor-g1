# ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

[![CI](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml/badge.svg)](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml) · [简体中文](README.zh-CN.md) · [Architecture](SPEC.md) · [C-model](model/cmodel/README.md) · [Roadmap](docs/00-overview.md) · [Apache-2.0](LICENSE)

**ChiTensor G1 is an open GPU architecture for parallel computing and AI.** You can run its C11 memory model on a CPU and compare an INT8 matrix engine in C, Python and SystemVerilog. No GPU or vendor SDK is required.

## What happens when you pad a tensor row by 256 bytes?

Start at byte 0 and read one 256-byte stripe from each of 32 rows. At a row pitch of 4096 bytes, two of G1’s six HBM stacks get no requests. Increase the pitch to 4352 bytes and each stack gets four to six.

![Requests to stacks S0 through S5. At 4096 bytes the counts are 12, 5, 0, 10, 5, 0. At 4352 bytes they are 4, 5, 6, 6, 6, 5.](docs/hbm-burst.svg)

Padding costs **6.25%** more space in this example. It can also make the distribution worse. At 65536 and 65792 bytes, the busiest stack goes from 6 to 10 requests. These are address counts. Measuring throughput also requires controller queues, cache behavior and timing.

### Run the experiment

On Linux or macOS, use Git and a C11 compiler. The [example](model/cmodel/examples/hbm_burst.c) calls the [same mapper](model/cmodel/src/memory/hbm/map.c) as the library.

```sh
git clone https://github.com/zcyyds7/chitensor-g1.git
cd chitensor-g1
cc -std=c11 -Imodel/cmodel/include model/cmodel/examples/hbm_burst.c model/cmodel/src/memory/hbm/map.c -o hbm_burst
./hbm_burst
```

Try `./hbm_burst 4352 256` to change the starting address. Both arguments are in bytes and must be multiples of 256. The first is the row pitch, the second is the starting offset. See the [16,384-window study](docs/02-memory.md) for how the results vary with the starting address.

## What runs today?

| Area | Try it | Scope |
| --- | --- | --- |
| Matrix engine | [Instruction encoding](arch/isa/ctm.yaml) · [RTL](rtl/compute/matrix/ctm_g0.sv) · [Replay](verification/directed/ctm.py) | G0 computes a 64 × 64 tile from signed INT8 inputs, accumulates in 32 bits and writes the result back. The replay includes reset, invalid instructions and stalled writes. |
| Memory | [C interface](model/cmodel/include/chitensor) · [Tests](model/cmodel/tests) | Address translation, masked loads and stores, scratchpad access, DMA, cache metadata, memory ordering and HBM mapping. |
| Inference | [Submission checks](model/cmodel/src/inference/contract.c) | Checks tensor layouts, weight shards and KV cache descriptors for prefill and decode. End-to-end LLM execution is still open. |
| G1 design | [Parameters](arch/params/g1.yaml) · [GEMM model](model/perf/src/budget.py) | Four compute dies, two I/O dies and six HBM stacks are under review. Throughput estimates are analytical upper bounds. |

G0 is the prototype. G1 is at architecture review (M0). The project has no fabricated chip or measured board performance yet.

## Build and verify

From the repository root, use CMake 3.20+ and a C11 toolchain. This also builds `hbm_burst`. With Visual Studio, run `out\cmodel\Release\hbm_burst.exe` in PowerShell.

```sh
cmake -S model/cmodel -B out/cmodel -DCMAKE_BUILD_TYPE=Release
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure
```

For the Python studies and the 24-case matrix comparison, use Python 3.10+ in a virtual environment and GCC or Clang on Linux.

```sh
python -m pip install PyYAML
python scripts/ci/check_plan.py
python model/perf/src/budget.py --pitch-study
python verification/directed/ctm.py --c-only
```

To replay the same vectors in SystemVerilog, install Icarus Verilog and run `python verification/directed/ctm.py`. To compare both HBM models and check the figure above, run `python verification/directed/hbm.py out/cmodel/hbm_burst`. See the [verification workflow](.github/workflows/ci.yml) for the complete sequence.

## Contribute an experiment

Can you find a pitch where the busiest stack changes when the base moves by one stripe? Include both offsets, the pitch and the per-stack counts in a [workload report](https://github.com/zcyyds7/chitensor-g1/issues/new?template=workload.yml). For code changes, see the [contribution guide](CONTRIBUTING.md). Ask design questions in [Discussions](https://github.com/zcyyds7/chitensor-g1/discussions).

[License](LICENSE) · [Notice](NOTICE) · Author contact `740033240@qq.com`
