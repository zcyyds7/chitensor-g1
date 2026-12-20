"""Steady-state upper bounds for a large tiled GEMM. All bandwidths are decimal."""
import argparse
from math import ceil, prod
from pathlib import Path

import yaml


PARAMS = Path(__file__).resolve().parents[3] / "arch/params/g1.yaml"


def load_params():
    cfg = yaml.safe_load(PARAMS.read_text(encoding="utf-8"))
    c, m, x = cfg["compute"], cfg["memory"], cfg["experiment"]
    if prod(c["engine_grid"]) != c["matrix_engines_per_cluster"]:
        raise ValueError("Engine count disagrees with grid")
    if prod(x["cluster_grid"]) != c["clusters_per_chiplet"]:
        raise ValueError("Cluster grid must cover one chiplet")
    if m["hbm3e_stacks"] % m["io_dies"] or cfg["partitions"]["count"] % c["chiplets"]:
        raise ValueError("G1 requires symmetric memory and compute partitions")
    for key in ("hbm_payload_fraction", "l2_payload_fraction", "multicast_fraction",
                "l2_resident_fraction"):
        if not 0 <= x[key] <= 1:
            raise ValueError(key)
    return cfg


def d2d_tbps(cfg):
    io = cfg["io"]
    links = cfg["compute"]["chiplets"] * cfg["memory"]["io_dies"]
    return (links * io["d2d_lanes_per_direction_per_pair"] *
            io["d2d_gbps_per_lane"] * io["d2d_payload_fraction"] / 8000)


def map_stripe(cfg, stripe):
    """Partition-relative physical stripe -> stack and partition-relative row."""
    m = cfg["memory"]
    row, column = divmod(stripe, m["hbm3e_stacks"])
    rotation = sum(row >> shift for shift in m["row_rotation_shifts"])
    return (column + rotation) % m["hbm3e_stacks"], row


def pitch_study(cfg):
    """Measure short bursts at contiguous and widely spaced physical origins."""
    m = cfg["memory"]
    starts = [i * step for step in (1, 12007) for i in range(8192)]
    print("32 requests per window, busiest stack count over 16384 windows")
    print("pitch_B   mean   p95   max")
    for pitch in (4096, 4352, 8192, 8448, 8704, 65536, 65792):
        step, remainder = divmod(pitch, m["stripe_bytes"])
        if remainder:
            raise ValueError("Pitch must be stripe aligned")
        peaks = []
        for start in starts:
            counts = [0] * m["hbm3e_stacks"]
            for i in range(32):
                stack, _ = map_stripe(cfg, start + step * i)
                counts[stack] += 1
            peaks.append(max(counts))
        peaks.sort()
        p95 = peaks[ceil(len(peaks) * 0.95) - 1]
        print(f"{pitch:7} {sum(peaks)/len(peaks):6.2f} {p95:5} {peaks[-1]:5}")


class CapacityError(ValueError):
    """A requested panel group cannot be retained in the allocated L2 capacity."""


def gemm(cfg, grid, dtype, *, multicast=None, panels=None):
    c, m, x = cfg["compute"], cfg["memory"], cfg["experiment"]
    if multicast is None:
        multicast = x["multicast_fraction"]
    if panels is None:
        panels = x["panels"]
    if not 0 <= multicast <= 1 or min(panels) < 1:
        raise ValueError("Invalid reuse assumptions")
    elem = {"fp8": 1, "bf16": 2, "tf32": 4}[dtype]
    tm, tn = map(int, c["matrix_tile"].split("x"))
    rows, cols = x["cluster_grid"]
    cm, cn = tm * grid[0], tn * grid[1]
    height, width = rows * cm, cols * cn
    k = x["k"]
    # Traffic per chiplet macro tile. No cross-chiplet reuse or C read.
    work = 2 * height * width * k
    spm = (cm + cn) * k * elem * rows * cols
    unique = (height + width) * k * elem
    l2_read = spm - (spm - unique) * multicast
    # All input panels in a group are retained. Charge each exactly once.
    resident = (height * panels[0] + width * panels[1]) * k * elem
    available = m["l2_mib_total"] * 2**20 / c["chiplets"] * x["l2_resident_fraction"]
    if prod(panels) > 1 and resident > available:
        raise CapacityError(f"Panel working set {resident} B exceeds L2 allocation {available} B")
    fills = resident / prod(panels)
    stores = height * width * x["output_bytes"]
    clocks = c["chiplets"] * c["target_frequency_ghz"] * 1e9
    compute = clocks * work / (k * c["matrix_cycles_per_k"][dtype])
    # Two single-port pools alternate roles. Count only the read pool here.
    read_bw = clocks * rows * cols * c["banks_per_pool"] * c["bytes_per_bank_cycle"]
    l2_bw = (clocks * m["l2_slices_per_chiplet"] * m["l2_bytes_per_slice_cycle"] *
             x["l2_payload_fraction"])
    hbm_bw = m["hbm_bandwidth_tbps"] * 1e12 * x["hbm_payload_fraction"]
    bounds = {
        "math": compute,
        "scratch": read_bw * work / spm,
        "L2": l2_bw * work / (l2_read + fills),
        "D2D": d2d_tbps(cfg) * 1e12 * work / max(fills, stores),
        "HBM": hbm_bw * work / (fills + stores),
    }
    return {name: rate / 1e15 for name, rate in bounds.items()}


def report(cfg):
    c, m, x = cfg["compute"], cfg["memory"], cfg["experiment"]
    print(f"D2D payload per direction {d2d_tbps(cfg):.3f} TB/s")
    print("Steady-state ceilings, dense PFLOP/s. A tie can have multiple limits.")
    print("engines dtype reuse        math scratch     L2    D2D    HBM    min")
    for grid in (c["engine_grid"], c["comparison_grid"]):
        for dtype in ("fp8", "bf16"):
            for title, multicast, panels in [
                ("unicast", 0, [1, 1]),
                ("shared", x["multicast_fraction"], [1, 1]),
                ("1x2", x["multicast_fraction"], [1, 2]),
                ("resident", x["multicast_fraction"], x["panels"]),
                ("ideal", 1, x["panels"]),
            ]:
                try:
                    bounds = gemm(cfg, grid, dtype, multicast=multicast, panels=panels)
                except CapacityError as error:
                    print(f"{prod(grid):7} {dtype:5} {title:9} {error}")
                    continue
                rates = " ".join(f"{v:6.3f}" for v in bounds.values())
                print(f"{prod(grid):7} {dtype:5} {title:9} {rates} {min(bounds.values()):6.3f}")
    print("Stack distribution for 6144 accesses starting at partition offset 0")
    for stride in (256, 1536, 4096, 65536, 2097152):
        counts = [0] * m["hbm3e_stacks"]
        for i in range(6144):
            stack, _ = map_stripe(cfg, i * stride // m["stripe_bytes"])
            counts[stack] += 1
        print(f"{stride:7} B: {counts}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pitch-study", action="store_true", help="probe short strided HBM bursts")
    if parser.parse_args().pitch_study:
        pitch_study(load_params())
    else:
        report(load_params())
