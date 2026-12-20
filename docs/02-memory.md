# Memory, interconnect and isolation

**English** · [简体中文](02-memory.zh-CN.md)

[Specification](../SPEC.md) · [Budget and stripe function](../model/perf/src/budget.py)

## 1. Data ownership

| Level | Scope | Ordering and failure |
|---|---|---|
| Vector registers and matrix slots | Explicitly allocated to a wave or workgroup | Track dependencies and isolate then clear state at context destruction |
| Scratchpad | 2 MiB per cluster, workgroup-relative offsets | Publish events after DMA completion. Barriers cover the specified group |
| Local L2 | 64 MiB per C, 32 slices of 2 MiB each, 64 B lines and 64 B/cycle per slice | Cache clean replicas only during read-only epochs. Route writable shared accesses and atomics to home |
| HBM | Three stacks per I die, controller resolves line conflicts | Acknowledge writes at device visibility. Propagate uncorrectable errors to dependent tasks |
| Host and peer | Explicit copies and driver-mapped P2P windows | Perform platform DMA synchronization before notifying the host |

Track read-only leases by physical page range. Forbid writable aliases including host, peer and other processes. Drain prior writes before granting a lease. Before re-enabling writes, stop issue, drain DMA, revoke read mappings, invalidate all replicas and TLB entries and wait for acknowledgments. Bypass replicas if exclusivity is uncertain. Remapping must follow the same rules. A writable L2 would require fresh directory, deadlock and reset reviews.

Device release publishes after prior writes reach home. Acquire observes the synchronization value before subsequent dependent accesses. Atomics serialize per address. Fences establish cross-address order. DMA submission alone gives no completion guarantee. Test message passing, racing atomics, revocation, aliases, retries and late responses during reset.

## 2. Address mapping

Translate 64-bit VA through the context page table and check permissions to obtain partition-relative physical offset `p`. Only privileged code programs page roots, physical bases, tenant IDs and generations. Validate the complete length, end overflow, bounds and permissions before access. Freeze page size, effective VA width, PTEs and recovery at M1A.

```text
stripe, byte = divmod(p, 256)
row, column = divmod(stripe, 6)
rotation = row + (row >> 3) + (row >> 7) + (row >> 11) + (row >> 15)
stack = (column + rotation) mod 6
io_die = stack mod 2
local_stack = floor(stack / 2)
stack_offset = partition_base[stack] + 256 * row + byte
```

Rotation permutes the six columns within one row. Allocate equal, stripe-aligned, disjoint ranges per stack and partition, rounding down from the smallest usable stack. Exclude fragments and reserved areas from discovered capacity. Over 6,144 accesses at 256 B stride each stack sees 1,024 requests. At 4 KiB stride the range is 1,016 to 1,032. Also test other origins, pages, partitions, channels and row-buffer conflicts.

## 3. On-die and package fabrics

Each C has a 3×4 cluster grid. Evaluate a 2D mesh with distributed L2 and D2D at opposite edges. Allocate independent virtual channels and reserved credits for requests, writes, returns and control. Responses must drain under request congestion. Start with dimension-order routing and asynchronous FIFOs for crossings. Merge matching read-only DMA lines within a bounded window and replicate to destinations with reserved capacity. A slow destination refetches independently. Correctness must tolerate partial residency.

| Link | Proposed budget | Constraint |
|---|---|---|
| C/I pair | 320 lanes × 32 Gb/s per direction, 1.28 TB/s raw and 1.024 TB/s at 80% efficiency | Eight pairs in a 4×2 topology. Balanced reads need 0.9 TB/s per pair, at least 70.3125% efficiency |
| I0 ↔ I1 | Independent management channel and forwarding queues, bandwidth open | Direct C/I data paths. Budget remote host, external forwarding and reset broadcasts separately |
| External CT-Link | Six ports per I at 100 GB/s per direction each | CRC, replay, sequence numbers, flow control, timeouts and isolation. P2P before collectives |
| PCIe | One x16 interface on the primary, Gen6 target with Gen5 fallback | Account separately for protocol overhead, IOMMU, host bandwidth and NUMA |

The 8.192 TB/s aggregate assumes balanced one-way traffic. A single C is limited to 2.048 TB/s. At 0.9 TB/s and a hypothetical 100 ns round trip a link needs 90,000 B in flight, or 1,407 requests of 64 B or 352 aggregated requests of 256 B. Size tags, credits and buffers using real latency. [Physical and energy review](04-silicon.md)

Transactions carry origin, destination, partition, address space, generation, sequence, operation, length, mask, ordering and error state. Prevent repeated writes or atomics on replay through duplicate suppression or end-to-end confirmation. If confirmation history is lost, fail the task and quarantine affected ranges. Exercise credit starvation, head-of-line blocking, reset races, reordering and permanent failures.

## 4. Partitions, reset and RAS

Split each C into two domains of six clusters with 16 L2 slices each. Each instance consumes roughly 1/8 of each stack. Quota shared queues, bandwidth and interrupts. Reserve recovery and control credits. Exclusive mode allows cross-domain read-only sharing. Partitioned merging includes the isolation domain in the key. Re-evaluate six-cluster performance independently of the full 3×4 case.

Stop issue, drain or isolate transactions, advance the generation, clear mappings and private state, then reallocate. Drop late completions by generation and wait for all old writes before page reuse. Drain the domain before generation wrap. Escalate failures beyond the local boundary to link or device recovery and notify affected contexts. Record first error, corrections, ownership, temperatures, throttling and replay counts. Limit tenant access to their own domain.

Public background on multi-die partitioning and physical links comes from [AMD CDNA 3](https://www.amd.com/content/dam/amd/en/documents/instinct-tech-docs/white-papers/amd-cdna-3-white-paper.pdf), [NVIDIA Blackwell Ultra](https://developer.nvidia.com/blog/inside-nvidia-blackwell-ultra-the-chip-powering-the-ai-factory-era/) and [UCIe rates](https://www.uciexpress.org/specifications/ucie-3-0). Link widths, efficiencies and address functions are ChiTensor assumptions.

## 5. Short bursts and row pitch

Long runs can hide short bursts of contention. For each pitch, start at stripes i and 12007×i for i from 0 to 8191. Each window samples 32 equally spaced stripes. Record the number of requests at the busiest stack. Reproduce with `python model/perf/src/budget.py --pitch-study`.

| Pitch B | Mean | P95 | Maximum |
|---:|---:|---:|---:|
| 4096 | 9.13 | 12 | 12 |
| 4352 | 7.13 | 8 | 8 |
| 8192 | 9.92 | 11 | 12 |
| 8448 | 7.46 | 9 | 10 |
| 8704 | 6.46 | 7 | 8 |
| 65536 | 6.01 | 6 | 8 |
| 65792 | 8.38 | 10 | 12 |

**Selective padding.** Evaluate 4096→4352 and 8192→8704 for compiler-private physically contiguous temporaries aligned to 256 B. Both cost 6.25% extra storage. Keep 65536 because one extra stripe increases P95 from 6 to 10. Preserve caller layout for public tensors, fragmented mappings and external buffers. These counts measure request concentration. Check mapping, controller queues, caching, copy cost and end-to-end latency on real traces before enabling the optimization.

The [memory reference](../model/cmodel/README.md) aligns the smallest usable stack and divides it into 1 or 8 partitions. Given a translated physical offset and nonzero length it checks the full interval before returning contiguous fragments, preserving output on failure.
