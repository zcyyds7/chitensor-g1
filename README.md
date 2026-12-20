# ChiTensor G1

<!-- SPDX-License-Identifier: Apache-2.0 -->

**Open GPU architecture · executable C-model · reproducible evidence**

Author contact: `740033240@qq.com`

[简体中文](README.zh-CN.md) · [C-model guide](model/cmodel/README.md) · [Contributing](CONTRIBUTING.md) · [Roadmap](docs/00-overview.md)

[![CI](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml/badge.svg)](https://github.com/zcyyds7/chitensor-g1/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Language](https://img.shields.io/badge/model-C11-orange.svg)](model/cmodel/README.md)
[![Stage](https://img.shields.io/badge/stage-M0%20design%20review-purple.svg)](docs/00-overview.md)

> **A public path from a GPU idea to evidence that other engineers can inspect, run and improve.**

ChiTensor G1 is an open, modular GPU architecture project for AI and HPC. It brings the architecture contract, C reference model, performance experiments, RTL prototypes and verification plan into one repository so that a contributor can follow a design decision from a sentence in the specification to a test and an implementation boundary.

The long-term vision is ambitious. We want an individual engineer, a university lab or a small hardware team to be able to start from an open GPU, validate real workloads, build a prototype, and eventually prepare credible inputs for a foundry, packaging partner or silicon program. The repository is designed to make that path public and reproducible. It does **not** claim that a tapeout, PDK sign-off or product performance has already been achieved.

## Why this project is worth opening

- **Architecture before folklore.** Observable behavior is written down before modules are implemented.
- **Evidence beside every claim.** Models, negative tests, directed replays and review gates are part of the project, not an afterthought.
- **One contract across the stack.** The C-model, RTL, compiler, driver and verification work can converge on the same ISA, memory and error rules.
- **A place for many kinds of contributors.** C and Python engineers, RTL designers, compiler developers, verification specialists, package and board engineers can work on separate boundaries without losing the system view.
- **Bilingual project documents.** The main specifications and C-model guides are maintained in English and Simplified Chinese.

## Current snapshot

| Area | Current state |
| --- | --- |
| Architecture | `0.2.1-draft`, preparing for the M0 design review |
| C-model | C11 reference contracts for device generations, dispatch, scratchpad, clean-cache leases, MMU translation, CT-M and HBM mapping |
| Verification | Standalone CTest coverage, strict C11 compilation and 24-case CT-M C/Python directed comparison |
| Performance | Assumption-driven bandwidth and tiled-GEMM studies with short-window contention checks |
| Silicon status | No qualified PDK, physical implementation, STA, package, power or foundry sign-off yet |

The last line is intentional. Clear limits make future measurements more valuable and give contributors a precise way to turn an assumption into evidence.

## Start here

```sh
python scripts/ci/check_plan.py

python model/perf/src/budget.py
python model/perf/src/budget.py --pitch-study

cmake -S model/cmodel -B out/cmodel -DCMAKE_BUILD_TYPE=Release
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure

python verification/directed/ctm.py
```

Requirements are Python 3.10+ with PyYAML, CMake 3.20+ and a C11 compiler. RTL replay and generic synthesis need Icarus Verilog and Yosys. See the [C-model guide](model/cmodel/README.md) for the API and ownership rules.

## What to contribute

Good first contributions are small, testable and connected to a public contract.

1. Add a missing negative test to an existing C-model module.
2. Implement one reserved module such as LSU range coalescing, direct memory callbacks or DMA completion.
3. Add a workload to the performance model and document its assumptions.
4. Extend the CT-M RTL replay or add an independent reference implementation.
5. Improve the compiler, runtime, driver, FPGA or board-facing interfaces.
6. Review the memory, ordering, RAS, DFT and packaging assumptions with real engineering evidence.

Read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request. A module is considered real when it has a public boundary, deterministic tests, a rejected-input path and synchronized English and Chinese documentation.

## Design map

| Layer | Responsibility |
| --- | --- |
| `arch/` | Parameters, ISA encodings, memory maps and schemas |
| `model/cmodel/` | Deterministic architectural behavior and ownership contracts |
| `model/perf/` | Bandwidth, capacity, contention and workload assumptions |
| `rtl/` | Compute, memory and interconnect prototypes |
| `verification/` | Directed, formal, protocol and independent checks |
| `software/` | Compiler, driver, runtime, firmware and tools |
| `hw/`, `flows/`, `silicon/` | Package, board, implementation, manufacturing and bring-up boundaries |
| `third_party/` | External tools, IP origins, versions and license manifests |

The C-model deliberately does not pretend to be a cycle-accurate simulator. Architectural values and faults belong in the reference model. Latency, arbitration, queues, cache replacement and physical limits belong in performance, transaction-level and RTL models.

## Roadmap

- **M0** — freeze an executable architecture contract and its acceptance evidence.
- **M1–M3** — grow the G0 kernel path, compiler/runtime boundary and FPGA prototype.
- **M4–M7** — calibrate memory, multi-die links, RAS, DFT, package and power assumptions.
- **M8–M10** — only after qualified inputs, complete physical implementation, manufacturing test, bring-up and product evidence.

Milestones are gates, not marketing promises. The [development plan](docs/00-overview.md) records dependencies and exit criteria.

## License

Original project files are released under the **Apache License 2.0**. It permits commercial use and modification, requires preservation of license and copyright notices, and includes an express contributor patent grant. Third-party tools, specifications, IP and generated artifacts remain under their own terms and must be recorded in `third_party/manifests/` before inclusion.

See [LICENSE](LICENSE) and [NOTICE](NOTICE) for the project notices. This repository is an engineering project and comes without a warranty of silicon behavior, performance, non-infringement or foundry acceptance.

## Join the build

If you care about open compute, reproducible hardware research or a practical route from architecture to silicon, open an issue with a concrete claim, a test, a workload or an interface proposal. The best contribution is one that makes the next engineering decision easier to verify.
