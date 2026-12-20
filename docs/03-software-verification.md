# Software, firmware and verification

**English** · [简体中文](03-software-verification.zh-CN.md)

[Development plan](00-overview.md) · [Instructions](01-compute.md) · [Memory ordering](02-memory.md)

## 1. Software and hardware ownership

| Component | Responsibility | Deliverables and checks |
|---|---|---|
| Compiler | Lower a controlled MLIR GPU/tensor subset to CT operations. Use an LLVM backend for selection, allocation and scheduling | Target version, features, code, relocation, constants, argument layout and workgroup resources. Test unsupported features, boundary shapes and numerical degradation |
| User runtime | Discovery, contexts, memory, streams, events, module loading, graphs and error queries | Shared semantics for G0 simulation and Linux backends through the published UAPI |
| Linux driver | Compute accelerator device lifecycle, buffer objects, VA, queues, synchronization, interrupts, isolation and recovery | Fixed-width fields, size and version in the UAPI. Reject unknown mandatory features and nonzero reserved bits. Keep private registers internal |
| Boot ROM and management firmware | Trust establishment, initialization, training, capabilities, scheduling, telemetry, DVFS, watchdog, isolation and updates | Record image version, boot cause, first fault, partition generation and recovery. Restore an approved bootable image after a failed upgrade |
| Libraries, frameworks and diagnostics | BLAS, tensor operators, collectives, framework adapters, profiling and diagnostics | Compare identical inputs across CPU reference, models, RTL, prototype and silicon. Disclose precision, workspace, fallback and versions |

G0 prioritizes discovery, context creation, buffer allocation and mapping, module loading, submission, completion, errors and teardown. G1 adds partitions, preemption, P2P and collectives. CUDA binary compatibility is outside scope. [MLIR GPU dialect](https://mlir.llvm.org/docs/Dialects/GPU/) · [Linux Compute Accelerators](https://docs.kernel.org/accel/introduction.html)

## 2. Minimal end-to-end transaction

1. Discover ISA versions, operations, queue depth, per-cluster resources and partition limits. Reject unsupported instructions, out-of-range relocations and impossible residency before execution.
2. A user descriptor includes type, size, version, context-local module handle, argument buffer, grid, workgroup, dependency fence and user cookie. The driver holds resource references, checks bounds and permissions and materializes a protected command. Editing the original descriptor must not change validated work.
3. Perform platform DMA synchronization, publish the producer index with release ordering and notify the device. The consumer acquires it and checks generation, length and space. Return a retryable status for a full queue and preserve outstanding entries.
4. Transfer A and B, wait for DMA, execute matrix operations and epilogue, then write results. Publish completion only after results reach the required visibility point. Interrupt or allow polling afterward.
5. Completion carries submission sequence, generation, cookie, result code and diagnostic reference. The driver synchronizes memory, signals the fence and releases references. Each accepted submission completes exactly once to the application.
6. On timeout, inspect execution state. For device loss or reset, fail pending fences explicitly, clear affected mappings and quarantine partial output. Applications decide when to replay non-idempotent work from known inputs.

Freeze layout, alignment, queue wrap, barriers, error codes and version compatibility tests at M1A. The CT-M pilot currently implements part of step 4 with a standalone command port.

## 3. Verification matrix

| ID | Independent reference and stimulus | Pre-silicon | Post-silicon |
|---|---|---|---|
| CMP-01 | C-model and scalar vectors for extremes, overflow, misalignment, tails, invalid slots and accumulation | Instruction replay, random stalls, reset, assertions and mapping | GEMM correctness, utilization, bank contention, frequency and power |
| MEM-01 | Inverse stripe map, address walks, aliases, competing atomics and ECC injection | Formal bounds and credits, reordered responses, page crossing and invalidation races | Full range, mixed traffic, thermal throttling, correction and scrubbing |
| SYS-01 | Four C and two I dies, boot roles, link failures and replay | TLM traffic, RTL subsystems, emulation and partition reset | Enumeration, training, P2P and scaling from two to eight cards |
| SW-01 | Common code object, old versions, corrupt arguments, full queue and timeout | Simulation backend, driver tests, FPGA, sustained concurrency and cleanup | Applications, upgrade rollback, power loss and compatibility |
| PHY-01 | PVT/RC, activity, scan, links and thermal models | Equivalence, STA, power, physical verification, test coverage and package signoff | CP/FT, binning, voltage/temperature/frequency, qualification and production correlation |
| VAL-01 | Fixed model, precision, batch, dataset, quality and observation period | Label analytical, cycle-model, simulator and FPGA evidence separately | Matched measurements, throughput, P50/P99, efficiency and error attribution |

**Model boundaries.** The [C-model guide](../model/cmodel/README.md) defines directories, integration and interfaces. The C-model owns architectural state independently of RTL. Performance models estimate bandwidth, queuing, stalls and utilization. TLM handles transactions, RTL handles cycles and protocols, and FPGA tests host integration. Adapters drive and observe signals. [NVDLA hardware project](https://github.com/nvdla/hw)

**Regression levels.** Check configuration, affected modules and deterministic examples on each change. Run multi-seed, protocol and injection suites nightly. Integration candidates run firmware, driver, full-system, low-power and workload checks. Tapeout candidates add final gate replay, signoff and version provenance. Reproduce failures from configuration, command, input, seed and the earliest discrepancy.

## 4. Performance acceptance

| Workload | Controls | Report |
|---|---|---|
| GEMM and training | M/N/K, transpose, precision, scaling, accumulation, output, error, optimizer and convergence | Useful FLOP/s, time to target, throughput per watt, hotspots and fallbacks |
| Inference | Weights, quantization quality, context and generation length, concurrency and KV format | Prefill and decode separately, time to first token, per-token and tail latency |
| HPC | FP64, size, sparsity pattern, error and residual | Sustained rate, iterations, effective bandwidth and energy |
| Multi-card and tenants | Device count, topology, message size, partitions, competing traffic and faults | Algorithmic bandwidth, direction, scaling, P99 with and without contention and recovery time |

Retain raw times, board power samples, warmup, repetitions, spread, temperature, software versions and fallback details. Capture matched H200 baselines when available. State the evidence level for model-to-device comparisons and reserve product claims for matched measurements.
