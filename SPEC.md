# ChiTensor G1 architecture specification

**English** · [简体中文](SPEC.zh-CN.md)

**0.2.1-draft · 2026-12-19 · Preparing for M0 · Maintained by the architecture lead**

ChiTensor G1 targets data-center AI training, inference and HPC. The first generation covers parallel compute, vectors, tensors, memory and collectives. Graphics and media pipelines are out of scope. Software migration targets source code, frameworks and operator interfaces.

## 1. Authority and decisions

This document defines observable behavior, scope and acceptance criteria. [g1.yaml](arch/params/g1.yaml) holds product parameters. [ctm.yaml](arch/isa/ctm.yaml) defines the pilot matrix encoding. Resolve any discrepancies and rerun affected checks before freezing a contract. All decisions remain candidates under the [development plan](docs/00-overview.md).

| ID | Proposed decision | Rationale | Reopen when |
|---|---|---|---|
| SYS-01 | One logical device, four identical compute dies and two identical memory and I/O dies | Each I/O die serves three HBM stacks. Each compute die reaches both directly | Routing, edge bandwidth, boot coordination or power limits fail |
| CMP-01 | Evaluate four logical 64×64 engines per cluster first, retain eight for comparison | Scratchpad and L2 bandwidth limit the gain from doubling the arrays | Calibrated or measured results favor another point at equal area and power |
| MEM-01 | Stripe across six HBM stacks at 256 B and serialize conflicting accesses at the home controller | Use both I/O dies and assign disjoint ranges to partitions | Hot spots, atomic contention, sustained bandwidth or interference exceed limits |
| SW-01 | Share instruction semantics, capability discovery and queue versions across G0 and G1 | G0 provides a strict subset for early software testing | Encoding, ordering, errors or ABI behavior changes |
| PHY-01 | Sign off the two die designs individually and check the interposer and package together | The processes, test access and frequencies differ | Process, IP, package or power profile changes |
| VAL-01 | Use H200 SXM at matched precision for single-card, scaling and efficiency comparisons | Record dense, sparse, vector and matrix results individually | Baseline configuration, software, quality targets or measurement windows change |

## 2. Product comparison and resource budget

| Metric | Public H200 SXM reference | G1 four-engine point | Measurement |
|---|---:|---:|---|
| Memory | 141 GB | 6 × 36 GB = 216 GB nominal | Allocatable bytes after reserves, repairs and ECC |
| Peak HBM | 4.8 TB/s | 7.2 TB/s | Read, write, mixed and strided traffic at thermal equilibrium with ECC |
| Dense FP8 | 1.979 PFLOP/s inferred | 3.146 PFLOP/s | GEMM including scaling, accumulation and stores |
| Dense FP16/BF16 | 0.9895 PFLOP/s inferred | 1.573 PFLOP/s | Matched precision and error budget |
| Dense TF32 | 0.4945 PFLOP/s inferred | 0.786 PFLOP/s | Identical input rounding and accumulation |
| Dense INT8 | 1.979 POP/s inferred | 3.146 POP/s | Signed inputs, INT32 accumulation |
| Vector FP32 | 67 TFLOP/s | 73.728 TFLOP/s | FMA, reduction and bandwidth-limited throughput |
| Vector FP64 | 34 TFLOP/s | 36.864 TFLOP/s | FP64 FMA, DGEMM, sparse and scientific workloads |
| Board power | Up to 700 W | 550 W nominal, 700 W configurable ceiling | Frequency, average board input, transients, temperature and throttling per profile |

The H200 table lists sparse FP8, BF16/FP16, TF32 and INT8 rates of 3,958, 1,979, 989 and 3,958 trillion operations per second respectively. The dense estimates halve those rounded figures under a 2× assumption. H200 separately lists 67 TFLOP/s for FP64 Tensor Core execution. G1 has no equivalent FP64 matrix commitment. Report precision and sparsity explicitly and avoid adding mutually exclusive peaks. [NVIDIA H200 specifications and footnotes](https://www.nvidia.com/en-us/data-center/h200/)

Use decimal GB and TB/s and binary KiB and MiB. At the proposed 2 GHz, peak matrix rate is `4 × 12 × 4 × 64 × 64 × 2 ops/MAC × 2 GHz`. The 8-bit path runs at full rate, 16-bit at half and TF32 at one quarter. The vector path has `48 × 12 × 32 = 18,432` lanes with half-rate FP64. The clock target awaits technology mapping and STA. Advertise sparsity, INT4, CXL and additional formats only after independent validation.

## 3. Top-level data paths

```mermaid
flowchart TB
  H["Host PCIe x16"] --> I0["I0 primary · 3 HBM controllers"]
  L0["6 external CT-Link ports"] <--> I0
  L1["6 external CT-Link ports"] <--> I1["I1 secondary · 3 HBM controllers"]
  I0 <--> H0["HBM 0 / 2 / 4"]
  I1 <--> H1["HBM 1 / 3 / 5"]
  I0 <-->|Management and forwarding| I1
  I0 <--> C0["C0"]
  I0 <--> C1["C1"]
  I0 <--> C2["C2"]
  I0 <--> C3["C3"]
  I1 <--> C0
  I1 <--> C1
  I1 <--> C2
  I1 <--> C3
```

Each C die has 12 clusters, 64 MiB of L2, a local NoC, two D2D interfaces, RAS and power control. Each cluster includes 12 vector cores of 32 lanes, four matrix engines, 2 MiB of scratchpad, scalar control, registers, LSU, tensor DMA and synchronization resources. Totals are 48 clusters, 192 matrix engines, 576 vector cores, 96 MiB of scratchpad and 256 MiB of L2. Tags, ECC, redundancy and repair structures require additional area.

I0 owns enumeration, boot and global scheduling. I1 synchronizes configuration and exceptions over a separate control path. Both terminate local HBM and external CT-Link. Budget inter-I forwarding separately from ordinary direct C-to-HBM traffic. PCIe targets Gen6 x16 with Gen5 fallback. CXL 3.1 is optional. The longer-term goal is 12 external links at 100 GB/s per direction per port. Validate two-card transfer and recovery first.

## 4. Programming model and isolation

- A queue submits a grid. Each workgroup resides in one cluster. Waves contain 32 lanes. The compiler declares registers, scratchpad, accumulator, barrier and feature needs. Reject requests that can never reside.
- CT-S covers scalar control, CT-V vectors, CT-M matrices and CT-C DMA, synchronization and collectives. Restrict management and isolation operations to privileged execution. [Compute and ISA](docs/01-compute.md)
- The driver provisions per-process 64-bit virtual address spaces. Specify synchronization, atomics, DMA completion and host visibility together. Eight partitions target six clusters, 32 MiB L2 and about 27 GB nominal HBM each. [Memory and interconnect](docs/02-memory.md)
- Production acceptance includes trusted boot, firmware version control, IOMMU, partition reset, counter permissions, identity, memory protection and tenant cleanup. Propagate data corruption through failed completion. Cover SRAM and HBM correction, scrubbing, isolation and injection.
- G0 starts with a real single-cluster kernel, then extends to floating point, multiple clusters and multiple dies. [Software and verification](docs/03-software-verification.md)

## 5. Physical and power boundaries

Evaluate a 3 nm-class compute process. Select the I/O process based on PHY, HBM, area and power constraints. A 2.5D interposer carries six HBM3e stacks. The capacity target uses 36 GB stacks with a possible 144 GB variant using 24 GB stacks. Review package, substrate, board, VRM, cooling and test fixtures together. [Micron HBM3E](https://www.micron.com/products/memory/hbm/hbm3e) · [TSMC CoWoS](https://3dfabric.tsmc.com/english/dedicatedFoundry/technology/cowos.htm)

| Provisional 700 W budget | Limit | Accounting boundary |
|---|---:|---|
| 4 × C | 360 W | Compute, SRAM, NoC and local clocks. D2D PHY charged below |
| HBM subsystem | 150 W | Six stacks, controllers and HBM PHY |
| Remaining I/O logic, D2D, host and external PHYs | 110 W | Both ends of D2D, excluding the HBM subsystem |
| Board management, conversion loss and reserve | 80 W | Auxiliary supply included, refine with VRM curves and measurement |
| Total | 700 W | Measure at the board input and report cooling separately |

Derive a separate 550 W operating table from measured voltage-frequency curves, gating and memory and link states. Hardware enforces thermal protection and firmware records throttle causes. Process, PHY, power and packaging await signoff. [Silicon implementation, DFT and manufacturing](docs/04-silicon.md)

## 6. Freeze and changes

M0 requires matched workloads and measurements, supplier inputs, test strategy and cost risk. M1 freezes the first executable contract. Public changes to ISA, ABI, ordering, errors, partitions or power boundaries require versioning, impact analysis, models, positive and negative tests and migration guidance. Peaks remain targets during design. Published performance requires reproducible results and any MLPerf claim must follow its rules. [MLCommons Training](https://mlcommons.org/benchmarks/training/)

- **0.2.1-draft** adds the HBM partition and stripe-fragment reference, short-window pitch analysis, C-model API and bilingual maintenance rules.
- **0.2.0-draft** introduced primary and secondary I/O dies, kept the original eight-engine 6.291 PFLOP/s FP8 point for comparison, revised power accounting and units, and defined G0 and M0–M10.
- **0.1.0-draft** introduced four compute dies, one I/O die, six HBM3e stacks and the H200 comparison.
