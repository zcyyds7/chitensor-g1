# ChiTensor C-model

**English** · [简体中文](README.zh-CN.md)

[Project](../../README.md) · [Architecture](../../SPEC.md) · [CT-M](../../docs/01-compute.md) · [HBM](../../docs/02-memory.md) · [Design](DESIGN.md)

The C11 library models reset, dispatch, matrix arithmetic, memory access and DMA. It also validates inference submissions. The caller owns state and storage. An MMU translates addresses, and the direct backend can use a caller-supplied byte array. Timing and bandwidth belong to performance studies.

## 1. Module map

```text
model/cmodel/
├── CMakeLists.txt
├── README.md / README.zh-CN.md
├── DESIGN.md / DESIGN.zh-CN.md
├── include/chitensor/                  status.h, device.h, dispatch.h,
│                                      scratchpad.h, cache.h, mmu.h, inference.h,
│                                      ctm.h, hbm.h, dma.h, ordering.h,
│                                      memory.h, lsu.h
├── examples/                           hbm_burst.c
├── src/
│   ├── device/                        device.c
│   ├── dispatch/                      dispatch.c
│   ├── isa/
│   ├── compute/
│   │   ├── wave/
│   │   ├── scalar/
│   │   ├── vector/
│   │   ├── matrix/                      ctm.c
│   │   ├── numeric/
│   │   └── lsu/                        lsu.c
│   ├── inference/                       contract.c
│   ├── memory/
│   │   ├── scratchpad/                  scratchpad.c
│   │   ├── cache/                       cache.c
│   │   ├── mmu/                         mmu.c
│   │   ├── ordering/                    ordering.c
│   │   ├── direct/                      direct.c
│   │   └── hbm/                         map.c
│   ├── dma/                            dma.c
│   ├── sync/
│   ├── fabric/
│   └── ras/
└── tests/                              check.h, test_*.c
```

The first implementation phase contains complete contracts for device generations, dispatch admission, scratchpad ownership, the shared cache lease, page-table translation, direct memory, LSU range transfers, DMA completion, memory ordering, inference submission validation, matrix execution and HBM mapping. The remaining leaves reserve explicitly scoped work. Keep public declarations in `include/chitensor/`, private helpers with their owner and deterministic standalone tests in `tests/`. One CMake target lists every compiled source explicitly. New tests use a separate executable per module.

| Source path | State and responsibility | First acceptance case |
|---|---|---|
| `device` | Context, partition, reset generation and capability profile | Late response after reset |
| `dispatch` | Queue, descriptor validation, grid and workgroup admission | Workgroup exceeds a resource limit |
| `isa` | Shared front end for decode, feature checks and exception priority | Unsupported encoding has no side effects |
| `compute/wave` | PC, lane masks, register state, divergence and reconvergence | Inactive lanes never commit |
| `compute/scalar`, `compute/vector` | Uniform control, lane arithmetic, predicates, shuffles and reductions | Partial wave with inactive sources |
| `compute/numeric` | Shared format conversion, rounding, exceptions, NaNs and saturation | Boundary, tie, subnormal and overflow vectors |
| `compute/matrix` | Tile layouts, per-slot state, dot products, accumulation and stores | Current signed 8-bit INIT, ADD and STORE |
| `compute/lsu` | Expand lane accesses into byte ranges, split pages and lines, collect returns | Masked cross-page access with a fault |
| `inference` | Validate tensor, operator, DMA, weight-shard and KV-cache contracts | Invalid prefill/decode submission has no accepted path |
| `memory/mmu` | VA translation, permissions, ASID, TLB invalidation and page faults | Remap a page while requests are outstanding |
| `memory/direct` | Caller-owned physical memory callbacks and masked writes | Backend failure reports committed bytes without hiding the fault |
| `memory/scratchpad` | Workgroup-owned bytes and bounds | DMA into one region while another is consumed |
| `memory/cache` | Shared clean-line metadata, access classes, invalidation and bypass | Read-only lease revoked with a pending fill |
| `memory/ordering` | Per-address scalar atomics, scopes, acquire/release and fences | Acquire observes a compatible release |
| `memory/hbm` | Partition geometry, stripe mapping and backing-store interface | Current six-stack map and range checks |
| `dma` | Physical-memory and scratchpad transfer descriptors with completion bytes | A failed transfer cannot signal success |
| `sync` | Barrier and event generations | A late event is ignored |
| `fabric`, `ras` | Destination and transaction identity, replay, poison, faults and recovery | Duplicate reply or poisoned read across reset |

### Data flow and cache policy

1. `device → dispatch → isa → compute` owns architectural execution. A wave holds registers and masks. Arithmetic modules compute results. Only a successful instruction commits its defined effects. The standalone CT-M decoder stays with its engine until a second instruction family needs common decode.
2. `lsu → mmu → cache / ordering → fabric → hbm` handles global accesses. Fetch, scalar loads and vector reads enter the shared cache through **instruction**, **scalar** and **vector** client classes. Start with immutable code, read-only broadcast constants and coalesced clean vector loads respectively. A separate cache instance represents `l2` at compute-die scope. Tensor DMA may bypass the client cache. Writable shared data and atomics go to the home controller.
3. Use one clean-line representation in `memory/cache`. Key replicas by isolation domain, physical line, generation and lease epoch. Check permissions before lookup. Revocation blocks new fills, drains or discards stale responses, invalidates all clients and waits for acknowledgment before admitting writers. Include instruction invalidation on code replacement. TLB translations belong to the MMU. Explicit scratchpad accesses use local offsets and bypass cache lookup.
4. G0 starts with a direct backing-store path. For G1 compare that path against optional clean replicas with identical legal inputs and synchronization. Compare values, faults and completion ordering. Keep hit rates, replacement, MSHRs, bank conflicts, arbitration and latency in `model/perf`. Adapters belong in `model/verilator` or `verification`. A physical L3 requires separate traffic and area evidence.

### Implementation sequence

The LSU can access direct storage through the MMU. DMA moves data between physical memory and scratchpad. The ordering model records atomic updates and compatible release/acquire events. Inference currently stops at submission validation. Numeric conversion, wave and vector execution, queue management and multi-die recovery remain open.

### Public design references

- NVIDIA Hopper combines L1, texture and shared storage, and PTX specifies synchronization across asynchronous access paths. G1 models resource sharing separately from visibility. [Hopper](https://docs.nvidia.com/cuda/hopper-tuning-guide/) · [PTX](https://docs.nvidia.com/cuda/parallel-thread-execution/)
- AMD documents separate instruction, scalar and vector clients and a per-XCD L2 in CDNA 3. Intel exposes explicitly managed workgroup-local storage. These distinctions motivate G1's access classes and scratchpad. [AMD L2](https://rocm.docs.amd.com/projects/rocprofiler-compute/en/docs-10.2.0/conceptual/cdna/l2-cache.html) · [CDNA 3](https://www.amd.com/content/dam/amd/en/documents/instinct-tech-docs/white-papers/amd-cdna-3-white-paper.pdf) · [Intel SLM](https://www.intel.com/content/www/us/en/docs/oneapi/optimization-guide-gpu/2025-0/shared-local-memory.html)
- NVDLA builds separate buffer, DMA and MAC components. gem5 exposes register state and distinct memory pipelines. The simulator boundary also draws on the cache machinery in GPGPU-Sim and the trace workflow in Accel-Sim. [NVDLA C-model](https://raw.githubusercontent.com/nvdla/hw/nvdlav1/cmod/Makefile) · [gem5](https://gem5.googlesource.com/public/gem5/%2B/fbaa164b6a7275760066b62fb863501c67dd2ffe/src/gpu-compute/compute_unit.hh) · [GPGPU-Sim](https://github.com/gpgpu-sim/gpgpu-sim_distribution/blob/dev/src/gpgpu-sim/gpu-cache.h) · [Accel-Sim](https://github.com/accel-sim/accel-sim-framework)

## 2. Build and integrate

Run from the project root with CMake 3.20+ and a C11 compiler. Set `-DCMAKE_BUILD_TYPE=Release` when configuring single-configuration generators for optimized builds.

```sh
cmake -S model/cmodel -B out/cmodel
cmake --build out/cmodel --config Release
ctest --test-dir out/cmodel -C Release --output-on-failure
```

A parent project can call `add_subdirectory(model/cmodel)` and link `ChiTensor::cmodel`. The static target exports the include path. Standalone CTest registration is enabled only for a top-level build with `BUILD_TESTING` enabled. Each kernel or simulated context needs its own state and memory synchronization.

## 3. Current API

| Entry | Inputs and ownership | Result |
|---|---|---|
| `ctm_reset` | A valid caller-owned `struct ctm_state` | Invalidates the single slot. Clear the backing memory separately before reassignment to another tenant |
| `ctm_step` | Zero-initialized or reset state, decoded 64-bit word value, exclusive 2 MiB byte buffer | Executes one instruction. Returns OK, illegal encoding, bounds error or uninitialized slot in the documented numeric encoding. Rejection preserves memory and state |
| `ct_hbm_map` | Six usable prefix lengths in bytes, 1 or 8 partitions, partition ID, relative physical byte offset and nonzero length | Checks the whole interval and returns the first stripe fragment. On failure returns false with the output untouched |
| `ct_device_*` | Caller-owned capabilities and generation | Initializes, resets and checks late responses without hidden state |
| `ct_dispatch_*` | Caller-owned limits and workgroup descriptor | Reserves or releases resources without partial updates |
| `ct_scratchpad_*` | Caller-owned byte storage, owner and generation | Reads, writes and clears only for the authorized binding |
| `ct_cache_*` | Caller-owned metadata entries and a lease | Probes and fills clean lines, then rejects fills from revoked leases |
| `ct_mmu_*` | Caller-owned page entries, address-space request and generation | Translates authorized pages and rejects stale or overflowing ranges |
| `ct_linear_memory_*` | Caller-owned byte array and capacity | Physical reads and writes with byte write masks |
| `ct_lsu_load`, `ct_lsu_store` | Virtual range, mask and permissions | Loads require READ and stores require WRITE. Preflight checks all enabled bytes. A backend error reports bytes already transferred |
| `ct_inference_validate_*` | Tensor, operator, DMA, weight shard and KV cache descriptors | Validates a submission without executing operators |
| `ct_dma_*` | Caller-owned scratchpad, physical-memory backend and one generation-bound descriptor | Transfers one range and reports all bytes or zero bytes after backend failure |
| `ct_ordering_*` | Caller-owned address cells, memory order, scope and generation | Records scalar atomic updates, release/acquire observations and fences |

For CT-M, assemble the word from little-endian bytes before passing it to C. Inputs use K-major signed bytes. Accumulation wraps modulo 2³² and stores use little-endian 32-bit words. Only slot 0 exists in G0. The pilot opcodes and fields are listed in [ctm.yaml](../../arch/isa/ctm.yaml).

HBM uses the smallest usable prefix across all stacks and equal 256-byte-aligned ranges. Keep the layout stable for the entire operation. Advance the offset by the returned length and reduce the remaining length by the same amount until zero. The caller owns page translation, permissions and all data movement. Reject an inaccessible interval before issuing any fragment. For offset 250 and length 100 in partition 0, the first span covers 6 bytes on stack 0 and the second covers 94 bytes on stack 1.

## 4. Verification and change rules

CTest checks overflow, little-endian stores, reset, unequal stack capacities, partition tails, invalid ranges, DMA ownership, backend failures, ordering scopes and generation reset, and all six columns for 65,536 rows. From the project root, `python verification/directed/ctm.py --c-only` compares C to an independent Python calculation. Omit `--c-only` to also replay transactions in SystemVerilog using Icarus Verilog. Only CT-M has RTL replay today.

For every behavior change, update the governing YAML and both language editions, test at least one valid and one rejected case, and rerun the standalone model plus affected RTL comparisons. Keep the reference independent of pipeline stages, arbitration order and internal RTL signals. Record the first mismatching instruction, input bytes, pre-state, output and random seed when a comparison fails.
