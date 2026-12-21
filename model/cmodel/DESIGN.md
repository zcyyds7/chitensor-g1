# ChiTensor C-model design

**English** · [简体中文](DESIGN.zh-CN.md)

[C-model guide](README.md) · [Architecture specification](../../SPEC.md) · [Memory contract](../../docs/02-memory.md)

This document is the ownership contract for the architectural reference model. It is intentionally separate from the performance model and from RTL implementation details.

## 1. Boundary

The C-model answers which state changes are legal and what values, faults and completion generations are observable. It does not estimate latency, choose an arbitration order or model a particular SRAM, PHY or queue depth. Those concerns belong to `model/perf`, transaction-level models and RTL verification.

Every public operation is deterministic for the same input state. Validation happens before mutation. A rejected operation leaves caller-owned state and output buffers unchanged. Reset is represented by a generation so that a response accepted before reset cannot commit afterwards.

## 2. Ownership and module graph

```text
device
  └─ dispatch
      └─ isa
          └─ compute/{wave,scalar,vector,matrix,lsu}
compute/{scalar,vector,matrix} -> compute/numeric
compute/lsu -> memory/{mmu,direct}
inference -> submission validation
memory/cache -> fabric -> memory/hbm
dma -> memory/{scratchpad,cache} and fabric
sync -> memory/ordering
ras -> device and fabric
```

| Module | Owns | Depends on | First code boundary |
|---|---|---|---|
| `device` | Device capabilities, online state and reset generation | Common status types | Initialize, reset and generation check |
| `dispatch` | Workgroup admission and resource reservations | `device` generation | Reject an over-limit reservation without changing counters |
| `inference` | Submission and tensor descriptor validation | Common status types | Reject invalid weight shards and KV cache descriptors |
| `isa` | Shared decode and feature checks once more than one instruction family exists | Architecture schemas | Illegal encoding has no side effect |
| `compute/wave` | PC, active mask, registers and reconvergence | `isa`, `numeric` | Inactive lanes cannot commit |
| `compute/scalar`, `compute/vector` | Uniform and lane-wise operations | `wave`, `numeric`, LSU | Masked arithmetic and shuffle |
| `compute/matrix` | Tile state, accumulation and stores | `numeric`, scratchpad | CT-M integer pilot |
| `compute/lsu` | Coalesced ranges and access faults | MMU, direct backend | Masked cross-page access |
| `compute/numeric` | Format conversion, rounding and exceptions | Architecture schemas | Boundary and overflow vectors |
| `memory/scratchpad` | Explicit workgroup-owned bytes | Common status types | Authorized read and write |
| `memory/cache` | Clean-line metadata, client classes and lease invalidation | Device generation | Shared line hit and revocation |
| `memory/mmu` | VA translation, permissions and TLB generations | Device generation | Remap rejects an old translation |
| `memory/ordering` | Atomic and fence visibility rules | Device generation | Acquire observes a released value |
| `memory/hbm` | Partition geometry and stripe mapping | Architecture parameters | Full-range validation and fragment mapping |
| `memory/direct` | Caller-supplied physical backing-store callbacks | MMU translation result | Read and masked write preserve callback failure semantics |
| `dma` | Transfer descriptor validation and completion bytes | Scratchpad, fabric, generation | Failed transfer cannot signal success |
| `sync` | Barrier and event generations | Ordering, device generation | Late event is ignored |
| `fabric` | Transaction identity, routing result and replay identity | Device generation | Duplicate response is idempotent |
| `ras` | Fault records and recovery scope | Device, fabric | Poisoned read reaches its owner |

`L1I`, `L1S` and `L1V` are access classes in `memory/cache`. They are not separate implementations. An L2 is another cache instance with a different scope and capacity. This keeps line identity, lease invalidation and reset handling in one place while still allowing independent client policies later.

## 3. State and data ownership

- Public structs are caller-owned. The model never allocates hidden device or cache state.
- A device owns the current generation. Contexts, dispatch reservations, scratchpad bindings and cache leases carry that generation.
- A scratchpad owns a byte span and one owner token. Rebinding does not erase bytes. The caller must clear a span before assigning it to another owner.
- The cache model stores metadata only. The backing store remains in the memory-system adapter. A clean line can be shared by several access classes, but a revoked lease cannot fill a line.
- The ordering table stores caller-defined scalar cells and visibility sequences. An acquire observation synchronizes only with a release whose scope it covers.
- HBM mapping returns one contiguous fragment at a time. It never performs a data copy and never changes the mapping during an operation.

## 4. Implementation slices

Admission, memory access, DMA and memory ordering can be tested separately. The LSU checks that the access type matches the load or store. Range checks use the last byte of a nonempty range. All enabled bytes are validated across pages before any backend call. If a later backend call fails, earlier fragments remain committed. Inference validation, CT-M and HBM mapping are individually callable. Full instruction execution, queue scheduling and multi-die recovery remain open.

Each implementation phase must add a public contract, a deterministic unit test and a negative test. A module is not considered implemented because its directory exists or because a performance estimate passes.

## 5. Invariants for future changes

- Decode and resource validation precede all reads and writes.
- No module reaches into another module's private state. Cross-module effects use a public contract or an adapter.
- Architectural results are independent of pipeline depth, arbitration and cache replacement choice.
- Any generation or lease mismatch is a rejection with no state mutation.
- Every behavior change updates the ISA or parameter source, both language documents and the affected CTest or directed replay.

## 6. Design evidence and judgment

Public architecture material supports a few strong engineering patterns. NVIDIA Hopper makes bulk tensor movement an explicit asynchronous engine, so compute issue and data movement can overlap. AMD CDNA documents a relaxed L1 vector-cache coherency model and a lower cache level where hardware coherency is maintained. NVDLA separates DMA, on-chip buffering and MAC execution because external memory cannot feed the array directly. OpenTitan tracks specification, development and sign-off as separate review states.

The project decisions that follow from those patterns are deliberate. C-model state is split by ownership rather than by a drawing's boxes. The shared cache core models clean replicas and lease revocation before any writable-coherence feature. Scratchpad and DMA remain separate because explicit movement has completion and failure semantics. Dispatch admission runs before compute so an impossible workgroup cannot partially commit. A cycle-accurate cache or queue model is not placed in this library because it would couple architectural correctness to a speculative microarchitecture.

References: [NVIDIA Hopper Tuning Guide](https://docs.nvidia.com/cuda/hopper-tuning-guide/), [AMD CDNA three architecture](https://www.amd.com/content/dam/amd/en/documents/instinct-tech-docs/white-papers/amd-cdna-3-white-paper.pdf), [NVDLA unit description](https://nvdla.org/hw/v1/ias/unit_description.html), [OpenTitan development stages](https://opentitan.org/book/doc/project_governance/development_stages.html).
