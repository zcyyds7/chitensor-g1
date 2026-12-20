# ChiTensor G1 development plan

**English** · [简体中文](00-overview.zh-CN.md)

**0.2.1-draft · Preparing for M0.** The [specification](../SPEC.md) defines the product and performance metrics. This plan sets the handoffs from inception to retirement. Owners are roles until individual reviewers are appointed. Experiments can start early. Passing a gate requires all of its dependencies.

## 1. Deliverables

| Object | Quantity and reuse | In-house scope | External inputs | Delivery |
|---|---|---|---|---|
| G0 | One cluster, simulation and FPGA | Common CT-ISA subset, queues, matrix/vector operations, memory, interrupts and driver | Board, DDR and host bridge | Replay cases, bitstream, host package and board results |
| G1-C | Four instances of one compute layout, strapped position | Clusters, L2, NoC, D2D adapter, DFT and power control | Compute PDK, SRAM compiler, PLL, D2D PHY and standard cells | Netlist, layout, signoff and wafer test |
| G1-I | Two instances of one I/O layout, PCIe on primary | HBM home, atomic ordering, IOMMU interface, queues, management, RAS and links | I/O process, HBM/PCIe/SerDes IP, analog and fuse macros | Separate signoff and tests of both straps and failure modes |
| HBM3e | Six stacks of one capacity, qualify each part number | Controller integration, training, recovery, bandwidth and thermal tests | Tested stacks, interface and thermal models, test limits, traceability and quality agreements | Qualified parts, compatibility, incoming checks and correlation across assembly |
| Interposer and package | Four C, two I and six HBM stacks | Placement, bumps, links, power and test access | Supply, substrate and interposer rules, assembly capability | Interposer layout, substrate package, drawings, BOM and assembly tests |
| Card and server | One-card bring-up, two-card links, four-card expansion, eight-card target | PCB, VRM, clocks, debug, cold plate, management and diagnostics | Power and cooling limits, host and lab | Manufacturable board, fixtures, firmware, driver, compiler, libraries and acceptance image |

Run G0 and G1 in parallel. G0 exposes software and ISA issues. Starting at M0, G1 must evaluate SRAM, PHYs, die edges, bumps, heat density and test access. A package problem discovered after RTL freeze can force a redesign across both dies.

## 2. Dependencies

```mermaid
flowchart TD
  M0["M0 Requirements and feasibility"] --> A["M1A Architecture and software contract"]
  M0 --> B["M1B Process, macros, package and test feasibility"]
  A --> P["M2A G0 software and FPGA"]
  A --> D["M2B G1 IP design and verification"]
  B --> F["M2C Trial synthesis, layout, power and test budgets"]
  A --> F
  D --> R["M3 Die integration and testability"]
  F --> R
  P --> S["M4A Multi-die and system verification"]
  R --> S
  R --> N["M4B Synthesis, DFT, equivalence and physical implementation"]
  B --> K["M4C Interposer, package, board and production test"]
  R --> K
  S --> Q["M5 Joint signoff"]
  N --> Q
  K --> Q
  Q --> T["M6 Data release, masks and manufacturing"]
  T --> H["M7 Sort, assembly and first silicon"]
  H --> V["M8 Characterization, qualification and pilot"]
  V --> MP["M9 Production and release"]
  MP --> E["M10 Sustaining and retirement"]
  H -. Errata and revision .-> A
  Q -. ECO and requalification .-> N
```

Solid arrows are exit prerequisites. Dotted arrows reopen a review. M2C consumes early M2B samples. M4C starts from M1B bump and power budgets, reconciles final ports at M3 and rechecks each M4B bump change. M5 reviews a single frozen release candidate.

## 3. Exit criteria

The receiving role reviews the evidence independently. Functional, PPA, package and pilot reports must refer to the same configuration. [Silicon implementation and manufacturing](04-silicon.md)

| Gate | Owner → reviewer | Minimum evidence |
|---|---|---|
| M0 | Product and architecture → system review | Workloads, accuracy, baseline device, dataset, power and cost limits. Record H200 replication gaps and confirm process, IP, memory, tools, package and pilot availability. Missing critical inputs limit work to exploration |
| M1A | Architecture and software → RTL and DV | Freeze the first ISA, numeric, queue, memory, exception and version contracts. Link each requirement to model, tests, counters and owner. Match independent vectors |
| M1B | Technology, package and DFT → architecture and physical | Obtain both process and IP revisions, authorized views, initial outlines, bump map, power and thermal models, test access and quotes. Establish fallbacks for frequency, area, yield and assembly |
| M2A | Prototyping and software → system DV | Compile, load and enqueue the same kernels on the model, RTL and FPGA. Compare GEMM, a complete small model with vector operations, error completion and reset recovery |
| M2B | IP design → independent DV | Per-block architecture, timing, RTL, assertions, coverage plan and fault injection. Exercise nominal, backpressure, reset and illegal cases |
| M2C | Physical and DFT → architecture | Trial synthesis and routing with real SRAM and PHY views. Return paths, congestion, power, test and channel budgets for matrix, L2 and D2D samples |
| M3 | Die leads → integration and backend | Review integrated lint, CDC/RDC, power intent, formal, coverage, co-validation and test controls. Deliver file lists, SDC, UPF, macros, test modes and limitations |
| M4A | System DV and software → product validation | Simulate or emulate four C and two I dies. Check eight partitions, recovery, boot, endurance and multi-card deadlock. Reconcile performance model and observed cycles |
| M4B | Synthesis, DFT and physical → signoff | Both dies complete mapping, scan insertion and reorder, equivalence, placement, CTS, routing, fill, extraction, ATPG and gate-level tests. Match netlist and layout provenance |
| M4C | Package, board and test → signoff | Reconcile every bump net, SI/PI, thermomechanical and manufacturability checks. Prepare boards, probe cards, load boards, vectors, lab access and plans |
| M5 | Signoff lead → tapeout review | One M4A/B/C release. Independently review timing, power integrity, physical verification, equivalence, DFT, security and reliability. Close blockers and bind waivers to owners, scope and expiry |
| M6 | Release and project leads → foundry and OSAT | Dual review of archives, options, top cells, units, checksums, readback and receipt. Track masks, engineering lots, wafers and assembly |
| M7 | Test and lab → characterization | CP, known-good die assignment, assembly, FT, safe power-up, ROM, HBM, PCIe, minimal kernel, reset and RAS. Preserve sample identity and triage |
| M8 | Product engineering and quality → production review | Multi-lot voltage, temperature and frequency sweeps, aging, package reliability, ATE correlation, yield, bins, cooling, compatibility, errata and cost meet approved thresholds |
| M9 | Manufacturing and release → operations and support | Controlled BOM, production programs and limits, serial trace, compatibility matrix, rollback firmware, performance reproduction and service procedures |
| M10 | Quality and architecture → change review | Monitor failures, returns, yield drift, errata and updates. Reopen affected gates. Retirement covers support dates, data erasure, spares and record retention |

## 4. Configuration, evidence and withdrawal

- Assign stable requirement IDs across domains, dies, test levels and scenarios. MEM-01 covers C-model mapping, controller RTL, formal properties, ATE address walks and silicon bandwidth. Changes must find all consumers.
- Track design, verification, physical and test status by IP as planned, implemented, verified or signed off. Evidence gaps cap the status at implemented. Overall readiness takes the least mature required object.
- Bind results to requirement, target, revision and local delta, configuration hash, tool and PDK/IP versions, constraints, mode, corner, command, seed, report checksum, owner and reviewer. Use `out/<target>/<run>/<stage>/` for working results and controlled storage for restricted and signed copies.
- Pin die, package, firmware, ABI and board versions together. Rerun affected reports after corner, macro, test mode or IP view changes even with identical RTL. [ECO impact matrix](04-silicon.md)
- Separate engineering handoff from manufacturing authority at M6. Mask release, ordering, fuse programming and publication each need their own authorization and receipt.

## 5. First review

1. Reproduce H200 SXM BF16 training, FP8 GEMM, long-context decode, FP64 and collective results at equal quality and power. Label estimates until baseline data exists.
2. Challenge the physical assumptions in parallel. Compare four and eight engines at equal area and power. Obtain both macro sets, D2D reach and HBM power models. Trial-place a cluster and memory path. Reopen topology if either I die cannot reach all four C dies.
3. Exercise submission, execution, stores, completion and recovery with a single-cluster integer GEMM before freezing software-visible behavior. Extend to floating point and multiple clusters under M1A and M2A.
4. Estimate direct cost per good package as `(4×good C + 2×good I + 6×HBM + interposer + assembly) / post-assembly yield + final test`. Track NRE, masks, IP licenses, boards, correlated yield and rework separately. Update with quotes and pilot lots before committing cost or schedule.

## 6. Choosing between proposals

| Decision | Comparison | Exit rule |
|---|---|---|
| One or two I dies | Hold six stacks, payload bandwidth and ports constant. Compare bumps per edge, reach, PHY power, substrate layers, forwarding and test cost | Eliminate infeasible routing, power or test access. Compare sustained bandwidth per cost and software complexity |
| Four or eight engines | Fix actual SRAM ports and frequency profiles. Include GEMM, narrow shapes, decode, mixed vector and HPC, broadcast, accumulation, stores, scan and hotspots | Meet area, 700 W, integrity and thermal limits, then compare effective work per watt at 550 W and disclose individual regressions |
| 36 GB or 24 GB stacks | Assess availability, yield, reserves, cooling, model residency and degraded bandwidth | Qualify each configuration for training, repair, injection, memory stress and thermal equilibrium. Discover capacity at runtime |
| Full first spin or test vehicle | Inventory unproven SRAM, D2D, clock, power and test IP against available silicon evidence, mask and rework cost | Review a test chip or package vehicle first for high-risk paths with insufficient silicon evidence. Feed results to M1B/M2C |

The separation of design and verification readiness draws on [OpenTitan hardware development stages](https://opentitan.org/book/doc/project_governance/development_stages.html). ChiTensor adds package, manufacturing, test and field gates.
