# Compute architecture and CT-ISA

**English** · [简体中文](01-compute.zh-CN.md)

[Specification](../SPEC.md) · [Parameters](../arch/params/g1.yaml) · [Encoding](../arch/isa/ctm.yaml)

## 1. Dispatch through writeback

Each cluster has 12 vector cores, scalar control, matrix engines and software-managed scratchpad. The command processor checks kernel metadata and selects an eligible cluster within the partition. The cluster allocates resources per workgroup and tracks PC, lane mask, dependencies and wait events per wave.

- **Residency.** Take the minimum limit from vector and scalar registers, scratchpad, matrix slots, barriers, waves and workgroup count. Round allocations up to hardware granularity and skip zero requirements. Queue temporary shortages and reject requests above a cluster's total capacity.
- **Issue.** Choose ready waves, round-robin within a priority and age waiting requests. A scoreboard prevents premature reads, conflicting destination writes and barrier violations. A designated producer wave launches each matrix operation once. Peers wait on a group event.
- **Memory.** Coalesce active lanes into 64 B lines. Translate and authorize each page. Count completed DMA bytes and use generations to distinguish reused events. Publish only after scratchpad writes are visible. The compiler declares barrier participants and must honor early-exit rules.
- **Faults and preemption.** Start with workgroup-boundary switching and safe points for long tasks. If draining fails, terminate the context, expire its events, quarantine pending writes and complete reset cleanup. G0 does not checkpoint partial matrix operations.

## 2. Matrix data path

A 2×2 grid of logical 64×64 engines updates 128×128 results per outer product. For each K, read two 64-element segments of A and two of B. Broadcast along rows and columns. FP8 needs 256 B/cycle. BF16 spreads 512 B over two cycles. Trial a 16×16 physical subarray with segmented distribution. Check pipeline depth and partial-sum ordering against timing and numerical requirements.

| Resource | Four-engine candidate | Constraint |
|---|---|---|
| Scratchpad | 2 MiB, two 1 MiB single-port pools, 16 banks per pool at 16 B/cycle each | Read one pool and fill the other. Same-pool contention stalls. Conflict-free reads supply exactly 256 B/cycle |
| Accumulators | Two 64×64×32-bit slots per engine, 128 KiB per cluster | Separate storage allows compute and drain to overlap. Block reuse on writeback stalls |
| K blocking | Start at K=256 with 64 KiB FP8 or 128 KiB BF16 inputs per segment | Tune prefetch distance using latency, queue depth and conflict measurements |
| Writeback | Vector epilogue or dedicated drain, overwrite first | Charge quantization, scale, saturation, transpose and old-C reads to the kernel |

A 4×2 grid consumes 384 B/cycle. At the same 256 B/cycle read budget it can reach at most 2/3 of peak 8-bit throughput even with on-chip inputs. Cost extra ports, replicated buffers or reduced issue rate explicitly.

At 360 W across the four compute dies, peak FP8 allows about 114 fJ/op with four engines and 57 fJ/op with eight. That includes SRAM, vectors, clocks and on-die interconnect. Estimate switching and leakage from macro views and activity before selecting the sustainable operating point.

## 3. Pilot instruction contract

CT-M uses one little-endian 64-bit word for standalone execution. Fetch, control flow and executable headers await M1A. G0 accepts slot 0. G1 proposes eight workgroup-exclusive slots per four-engine cluster.

| Bits | Meaning |
|---|---|
| 7…0 | Opcode |
| 10…8 | Logical accumulator slot |
| 15…11, 31, 63…47 | Reserved, must be zero |
| 30…16 | X in 64 B scratchpad lines |
| 46…32 | Y in the same units |

| Opcode | Operation | Range |
|---|---|---|
| 0x40 | Initialize from zero and execute 64×64×16 S8 × S8 → I32, mark valid | Each input spans 16 lines, X and Y ≤ 32752 |
| 0x41 | Accumulate the same shape into a valid slot | Same as above |
| 0x42 | Store the slot to X in row-major order and preserve the slot | 256 consecutive lines, X ≤ 32512 and Y = 0 |

For each i,j multiply signed byte i of line X+k by signed byte j of line Y+k for k=0…15. Accumulate modulo 2³² and store least significant byte first. Software zero-pads K tails. Error priority is illegal encoding or unsupported slot (1), bounds (2), then uninitialized slot (3). Success is 0. Rejection must cause no reads, writes or slot changes. G1 must also check the workgroup allocation.

The G0 example uses 64 MAC lanes. Each K takes a paired read and 64 row updates. A multiply-accumulate takes 1,040 unstalled execution cycles. A store takes 256 accepted transfers of 64 B. Command and response cycles are additional. Both inputs arrive on `rd_valid && rd_ready`. Hold writes and responses stable under backpressure. Synchronous active-low reset invalidates the slot. Discard task output after reset because accepted writes may already be visible.

Before freezing FP8 E4M3/E5M2, BF16, FP16, TF32, FP32 or FP64, define variants, product precision, reduction tree, rounding, subnormals, NaN, infinity, overflow and scaling. Independently check vector FP32/64 FMA. Today's integer sample covers the three pilot opcodes.

## 4. Performance reasoning

Run the [budget model](../model/perf/src/budget.py). A full 3×4 cluster grid on one die covers 384×512 outputs with four engines per cluster. Use K=8192, FP8 or BF16 input and 2 B overwrite output. Each macro tile performs `2MNK` operations.

1. Let S be the sum of cluster input bytes and U the unique inputs. With fraction q of possible DMA savings, L2 reads are `S−q(S−U)`. Unicast still allows first-miss merging on the same line.
2. An r×c group retains `(rM+cN)K×input bytes`. Divide by rc for average fill per tile. Reject groups above the 32 MiB allocation per C die.
3. Charge L2 reads plus fills, HBM fills plus output, and the larger direction on full-duplex D2D. Efficiency factors approximate control and retry overhead.
4. Take the minimum rate across math, scratchpad, L2, D2D and HBM. Assume 80% L2 and HBM efficiency, q=75% and 2×2 panel residency.

| Engines per cluster | FP8 math | Unicast, no residency | 75% merge, no residency | 75% merge, 2×2 resident | BF16 resident |
|---|---:|---:|---:|---:|---:|
| 4 | 3.146 | 1.299 | 2.206 | 2.730 | 1.365 |
| 8 | 6.291 | 1.751 | 3.039 | 3.746 | 40 MiB exceeds budget, 1×2 gives 1.713 |

These are dense PFLOP/s ceilings. Four engines require 14 MiB for the FP8 group and 28 MiB for BF16. The comparison fixes data supply and leaves area, actual clock and power normalization open. It assumes perfect overlap, full occupancy, no conflicts or C reads and ignores startup, tails, drain and throttling. Measure narrow shapes, single-token decode, sparse, MoE and communication separately.

For hierarchical GEMM and asynchronous movement see [CUTLASS](https://docs.nvidia.com/cutlass/latest/media/docs/cpp/efficient_gemm.html) and the [Hopper Tuning Guide](https://docs.nvidia.com/cuda/hopper-tuning-guide/).
