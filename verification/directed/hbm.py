# SPDX-License-Identifier: Apache-2.0
"""Check the HBM example against the Python mapper and regenerate its README plot."""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "model/perf/src"))
from budget import load_params, map_stripe

PLOT = ROOT / "docs/hbm-burst.svg"


def expected(cfg, pitch, offset):
    memory = cfg["memory"]
    counts = [0] * memory["hbm3e_stacks"]
    for i in range(32):
        stack, _ = map_stripe(cfg, (offset + pitch * i) // memory["stripe_bytes"])
        counts[stack] += 1
    return [pitch, offset, *counts, max(counts)]


def run(binary, *args):
    result = subprocess.run([binary, *map(str, args)], capture_output=True, text=True,
                            check=True, timeout=10)
    return [list(map(int, line.split())) for line in result.stdout.splitlines()[1:]]


def render(rows):
    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 304" '
        'width="1000" height="304" font-family="DejaVu Sans, Arial, sans-serif">',
        '<title>ChiTensor G1 · 32 stripe requests per experiment, starting at byte 0</title>',
        '<rect width="1000" height="304" fill="#101d30" rx="14"/>',
        '<path stroke="#40506a" d="M500 26V278"/>',
    ]
    for x, row, color in zip((0, 500), rows, ("#ffb581", "#53dbc2")):
        svg.extend([
            f'<g transform="translate({x} 0)" fill="#f5f8ff">',
            f'<text x="34" y="50" font-weight="bold" font-size="29">{row[0]} B</text>',
            f'<text x="464" y="49" text-anchor="end" fill="{color}" font-size="21">'
            f'max {row[-1]} / 32</text>',
            '<path stroke="#60708b" d="M34 244H466"/>',
        ])
        for i, count in enumerate(row[2:-1]):
            cx = 70 + 72 * i
            svg.append(f'<g text-anchor="middle" font-size="21" transform="translate({cx} 0)">')
            svg.append(f'<text y="278" fill="#c0cede">S{i}</text>')
            svg.append(f'<text y="{232 - 12 * count}" font-weight="bold">{count}</text>')
            for j in range(count):
                svg.append(f'<rect x="-23" y="{232 - 12 * j}" width="46" height="10" '
                           f'rx="2" fill="{color}"/>')
            svg.append('</g>')
        svg.append('</g>')
    return "\n".join([*svg, "</svg>", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="path to the built hbm_burst executable")
    parser.add_argument("--write-plot", action="store_true", help="update docs/hbm-burst.svg")
    args = parser.parse_args()
    binary = args.binary.resolve()
    cfg = load_params()
    rows = run(binary)
    if rows != [expected(cfg, p, 0) for p in (4096, 4352, 65536, 65792)]:
        raise ValueError(f"Default burst mismatch: {rows}")
    mem = cfg["memory"]
    stripe = mem["stripe_bytes"]
    capacity = mem["hbm3e_stacks"] * mem["hbm3e_gb_per_stack"] * 10**9
    last = capacity - 32 * stripe
    for pitch, offset in [(stripe, last), (8192, 256), (8704, 123456 * stripe),
                          (4096, 32767 * 6 * stripe), (4096, 32768 * 6 * stripe)]:
        if run(binary, pitch, offset) != [expected(cfg, pitch, offset)]:
            raise ValueError(f"Mismatch at {pitch=} {offset=}")
    for invalid in [(0,), ("-256",), ("256X",), (257,), (256, 1), (256, last + stripe),
                    (2**64 - stripe,), (2**64,), (256, 0, 0)]:
        failed = subprocess.run([binary, *map(str, invalid)], capture_output=True, timeout=10)
        if failed.returncode != 1 or not failed.stderr:
            raise ValueError(f"Expected a diagnostic for {invalid}")
    plot = render(rows[:2])
    if args.write_plot:
        PLOT.write_text(plot, encoding="utf-8", newline="\n")
    elif PLOT.read_text(encoding="utf-8") != plot:
        raise ValueError("Stale HBM figure. Review changes and rerun with --write-plot.")
    print("HBM PASS: 9 C/Python burst comparisons, 9 rejected inputs, README plot")


if __name__ == "__main__":
    main()
