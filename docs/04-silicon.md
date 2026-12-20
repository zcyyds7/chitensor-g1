# Digital design through volume production

**English** · [简体中文](04-silicon.zh-CN.md)

[Development stages](00-overview.md) · [Scope](../flows/plan.yaml) · [Specification](../SPEC.md)

## 1. Implementation tracks

| Track | Inputs | Questions | Exit evidence |
|---|---|---|---|
| Public validation | Portable RTL, behavioral macros, open tools and redistributable libraries and processes | Can the logic be synthesized and the interface verified? How do structure, pipelining and congestion change? | Replay, generic synthesis and reproducible reports identifying the exact public platform |
| Product | Foundry-approved PDK, actual macros and parasitics, IP, package rules and qualified signoff tools | Can the design be fabricated and tested under the required process, mode, temperature, voltage, aging and package conditions? | Evidence per G1-C, G1-I, interposer and package, reviewed jointly at M5 |

Generic synthesis produces an abstract netlist. Technology mapping, placement and STA require appropriate process views. Area, clock and power data apply only to the tested technology. The product process, metal stack and licensed IP are still open.

## 2. Early experiments at M0 through M2

| Sample | Loads to preserve | Output and fallback |
|---|---|---|
| Compute cluster | Array quadrant, full operand width, double-buffered SRAM, realistic broadcast fanout, accumulator, store and scan overhead | Cell and macro area, wire length, energy per MAC and hotspots. Segment broadcasts or pipeline and recompute issue interval and occupancy |
| L2 to cluster | At least two competing sources, tag and data SRAM, ECC, long wires, response merging and credits | Requests per cycle, congestion and tail latency. Update bandwidth assumptions, redistribute slices or reduce frequency |
| Compute to I/O | Both PHYs, clock, ground, repair margin, training, replay, edge lengths and interposer escape | Bandwidth per millimeter, channel loss, energy and latency. Revisit placement before link width or topology |
| Memory and package | Concurrent bursts across three HBM interfaces, six-stack thermal coupling, GPU load steps and I/O straps | Thermal maps, voltage drop, VRM step response, warpage and simultaneous switching noise. Consider clock reduction, staggered training or smaller SKUs |

Start compute sensitivity studies at 2 GHz, a 500 ps cycle. Charge uncertainty, skew, cell delay, wires, crosstalk and setup to that period. Train and time inter-die links independently with elastic buffering. Estimate die area from cell area divided by utilization plus macros, halos, channels, PHYs, rings, redundancy and ECO spares. Check both logic and edge limits for each die.

**D2D lower bound.** Each C/I pair has 320 proposed lanes per direction, 640 total. That requires at least 1,280 data endpoints per C and 2,560 per I before clocks, sideband, repair, supply and returns. Each I also terminates 3,072 HBM data I/Os. Check layer count, bump pitch, escape, pad orientation and reach. Carrying 7.2 TB/s one-way payload at 80% efficiency costs 72e W dynamically for an energy of e pJ per transmitted bit across both ends. A hypothetical 0.5 pJ/bit costs 36 W in that direction alone. Validate against the PHY budget.

## 3. Front-end handoff

The hierarchy is unit → IP → cluster or controller subsystem → C/I die → logical package top → board system. Each level delivers parameter limits, build manifest, replaceable memory and PHY wrappers, interface timing, fault and reset tables, assertions and matching software tests. Disabled capabilities must agree across discovery, decode and constraints.

| Handoff | Inputs and work | Evidence and blockers |
|---|---|---|
| RTL to static checks | Pin elaboration, macros, test straps and file lists. Inspect width, signedness, loops, latches, multiple drivers, X propagation, reset and clock gates | Reproducible warning set. Explain truncation, black boxes and clock or reset crossings before handoff |
| Clocks and resets to CDC/RDC | Define always-on, DVFS, fabric, HBM, D2D, PCIe, links, scan and debug domains. Synchronize levels, handshake pulses and use asynchronous FIFOs or stable protocols for buses. Check reconvergence and Gray bus skew | Map each crossing to instances, assertions and constraints. Synchronize release by domain for asynchronously asserted resets. Review independent partition resets |
| Power architecture to UPF | Always-on management and error logging, gated clusters and IP power sequencing. Define rails, isolation values, retention, level shifters and state table | Exercise stop, drain, isolate, power down, power up, clock stabilization, restore and release. Invalidate or clear tenant data after power loss |
| DV to integration | Independent scoreboards, directed and constrained random simulation, formal, software co-validation, power-aware simulation and emulation | Evidence for mandatory requirements and analysis of coverage holes. Check assertion vacuity, formal assumptions, proof depth and fault injection |
| IP to physical | RTL/netlists, hierarchical pins, Liberty corners, LEF, GDSII or OASIS, CDL/SPICE, simulation and test models, exceptions, keepouts, supply and reliability rules | Reconcile pins, direction, width, supply, coordinates, layers and versions. Identify the stage affected by each missing view |

## 4. Synthesis, DFT and equivalence

1. Maintain clock roots, generated clocks, I/O delays, drive, load, relationships, budgets and exceptions in `hw/constraints`. Constrain functional, debug, shift, capture and MBIST separately. Record rationale, endpoints, hold handling and reviewer per false or multicycle path.
2. Run elaboration, inference, mapping, gating, power-cell insertion and physical optimization in `flows/synthesis`. Deliver hierarchical area, register and macro counts, fanout, violations, initial activity power, netlist, SDC and name mapping. Catch accidental SRAM expansion and MAC precision or pipeline changes.
3. Define access, test controllers and isolation wrappers in `rtl/dft`. Start scan architecture at M1B. Allocate chains, compression channels, domain lockups, on-chip clocks and power limits. Insert in RTL or mapping as required. Reorder after placement and verify connectivity.
4. Cover SRAM MBIST, redundancy analysis, repair and retest per macro. Record repair exhaustion, ECC injection and power recovery. Follow HBM vendor procedures. Support die loopback, assembled D2D tests and lane localization. Control JTAG, boundary scan and debug by lifecycle.
5. Separate stuck-at, transition and process-specific ATPG fault classes. Count total, detected, untestable, redundant, excluded, unresolved and aborted faults. Report coverage denominators, pattern volume, shift and capture power, tester memory, pins and duration. Approve thresholds per IP and quality target at M1B. Missing limits block M5.
6. In `flows/equivalence` prove each step from RTL to mapped netlist, pre/post scan functional mode, routing and ECO. Use sequential equivalence or a reviewable mapping for retiming. Archive black boxes, constants and unmatched points. Independently replay scan chains, ATPG and reset at gate level.

## 5. Physical implementation and signoff

| Step | Work and output |
|---|---|
| Floorplan and PDN | Place actual SRAM, PHY, PLL, DFT and always-on macros. Freeze pins, bumps, channels, keepouts and domains. Model package-to-macro supply, grid, decoupling, early IR and congestion |
| Placement | Address high fanout, replication, hierarchy crossings, density and scan reorder. Check legalization, setup, slew, load and routability |
| CTS | Build trees per mode. Check gating, insertion, skew, duty, pulse width, recovery/removal and crossings. Revisit setup and hold with propagated clocks |
| Routing and fill | Global and detailed route, crosstalk, antenna, redundant vias, shielding, density and fill. Retain final DEF, netlist, layout and extraction provenance |
| Extraction and STA | Extract post-fill SPEF for RC corners. Use approved scenarios for SI, variation, clock correlation and required voltage or aging effects. Report setup/hold WNS, TNS, endpoints, unconstrained paths and exceptions |
| Power and reliability | Capture VCD/SAIF or calibrated vectors for GEMM, decode, HBM, links, DVFS transitions, reset and ATPG. Close static and dynamic IR, EM, transient, thermal and power checks per domain |
| Physical verification | Run foundry DRC, LVS, ERC, antenna, density, DFM, ESD, latch-up and reliability checks on final data. Independently check top assembly, seal ring, markers, IP merge and readback |
| Gate simulation | Check startup, X propagation and test controls at zero delay. Back-annotate early and late SDF for reset, low power, scan and a minimal kernel. Audit annotation coverage, timing check switches and notifiers |

### Signoff scenarios and hard exits

- Generate scenarios by die × strap × legal power state × mode × PVT × RC × variation. Include minimum and maximum operating points, wakeup, training, debug, shift, capture and MBIST. Justify pruning. Foundry and IP define legal corners. Evaluate temperature extremes explicitly.
- Require setup and hold WNS ≥ 0 and TNS = 0 in every active scenario, with zero unintended unconstrained endpoints. Meet pulse, gating, recovery/removal and electrical limits using consistent final extraction, netlist, SDC and UPF.
- Close all equivalence comparisons and match LVS. Resolve rule errors. Bind waivers to rule, geometry or endpoints, approver, scope, version and expiry. Obtain written foundry consent where required.
- Each rail, macro, bump, metal layer, package and board must meet approved IR, EM, junction temperature, stress, test power and lifetime limits. Use process-specific rules. Deliver average and transient measurements separately.

## 6. Multi-die release

Trace each connection through logical port → PHY pad → microbump → interposer → peer or C4 → substrate → BGA → PCB. Specify origin, orientation, flip, units, lane reversal, polarity, repair and unconnected pins. Check returns, via arrays and current per bump. For fast links review channel models, crosstalk, jitter, eyes, training and error rates. Jointly qualify thermal cycling, warpage, mechanical load, cold-plate contact and loss-of-cooling throttling. Check interposer connectivity and process rules independently.

**Create an immutable manifest for each M6 release.** Deliver top cell, PDK and metal options, layout, layer map, dimensions, units, signoff reports, waivers, IP merge list, checksums and approvals for G1-C and G1-I individually. Track recipients and revisions of interposer, substrate, assembly, probe and ATE packages. Archive internal netlists, SDC, UPF, SPEF, SDF, tests and firmware. Update manufacturing state after independent readback, mask data preparation checks and foundry receipt. Staggered deliveries must pin compatible revisions.

| Change | Required revalidation |
|---|---|
| RTL, microcode, ISA or semantics | Requirements, reference model, software, DV, formal and all affected downstream steps |
| Timing, power or metal ECO | Patch equivalence, incremental route, extraction, affected STA scenarios, IR/EM, physical checks, scan and applicable patterns |
| SRAM, PHY, process libraries or rules | Reconcile views and rerun affected mapping, STA, power, physical, DFT and package analysis |
| Bump, link or substrate | Endpoint continuity, training, SI/PI, thermomechanical, ATE, board and assembly |
| Post-release defect | Quarantine lots and preserve prior records. Evaluate software workaround, metal respin and full-mask revision. Assign new versions and qualification scopes |

## 7. Wafer, silicon and production

| Sequence | Objective and records |
|---|---|
| Fabrication and CP | Trace process monitors and electrical results by lot, wafer and coordinates. Test opens/shorts, scan, memory repair and retest, preliminary speed and die loopback. Produce known-good die maps and pairing bins |
| Assembly and FT | Trace four C, two I and six HBM serials to assembly lot. Retest links, boundary scan, training, sensors and ports. Apply approved burn-in and system tests and preserve failure bitmaps |
| First power-up | In a protected lab configuration follow board sequencing for rails, clocks, reset, debug, ROM and logs. Enable SRAM, cluster, D2D, one stack, all memory and host queue in order. Then exercise integers, floating point, partitions and cards. Capture first-fault registers, waves, temperature and image before recovery |
| Characterization | Sample by lot and position. Sweep voltage, clock and temperature to establish operating windows and production margins. Correlate tester, board and model. Calibrate power and performance and record capacity, ECC, firmware and throttling |
| Qualification and pilot | Quality approves sample counts, lots and reject criteria for lifetime, humidity, temperature cycling, ESD, latch-up, package and board stress. Review escapes, overkill, yield, binning, throughput, rework and failure analysis |
| Sustaining | Bind serials to stepping, firmware, driver and BOM. Monitor corrections, replay, temperature and returns. Track errata through reproduction, localization, corrective action and regression. Start a respin when required |

## Public engineering references

- Public RTL-to-layout stages and platform configuration are documented by [OpenROAD](https://openroad.readthedocs.io/en/latest/main/README.html) and [OpenROAD Flow Scripts](https://openroad-flow-scripts.readthedocs.io/en/latest/user/FlowVariables.html).
- Reset crossing, timing, manufacturing test and physical checks are described by [Questa RDC](https://www.siemens.com/en-us/products/ic/questa-one/design-solutions/reset-domain-crossing/), [PrimeTime](https://www.synopsys.com/implementation-and-signoff/signoff/primetime.html), [TestMAX ATPG](https://www.synopsys.com/implementation-and-signoff/test-automation/testmax-atpg.html) and [Calibre nmDRC](https://www.siemens.com/en-us/products/ic/calibre-design/physical-verification/design-rule-checking/).
- Package and production test scope draws on [TSMC CoWoS](https://3dfabric.tsmc.com/english/dedicatedFoundry/technology/cowos.htm) and [Amkor test services](https://amkor.com/test-services/). Obtain actual rules from the chosen suppliers.
