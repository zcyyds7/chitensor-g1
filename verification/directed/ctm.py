"""Generate G0 instruction/response vectors from the C model, then replay in RTL."""
import argparse
import ctypes as ct
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

import yaml


ROOT = Path(__file__).resolve().parents[2]
ISA = yaml.safe_load((ROOT / "arch/isa/ctm.yaml").read_text(encoding="utf-8"))
OP = ISA["opcodes"]
STATUS = ISA["status"]
M, N, K = ISA["shape"]
LINE = 64
LINES = 32768


class State(ct.Structure):
    _fields_ = [("tile", ct.c_uint32 * (M * N)), ("initialized", ct.c_uint8)]


def encode(opcode, x=0, y=0, slot=0):
    word = 0
    for name, value in (("opcode", opcode), ("x", x), ("y", y), ("slot", slot)):
        shift, width = ISA["fields"][name]
        if not 0 <= value < 1 << width:
            raise ValueError(name)
        word |= value << shift
    return word


def generate(library):
    model = ct.CDLL(str(library))
    model.ctm_step.argtypes = (ct.POINTER(State), ct.c_uint64, ct.POINTER(ct.c_uint8))
    model.ctm_step.restype = ct.c_int
    model.ctm_reset.argtypes = (ct.POINTER(State),)
    model.ctm_reset.restype = None
    state = State()
    spm = (ct.c_uint8 * (LINES * LINE))()
    rng = random.Random(20261219)
    with open("spm.hex", "w", encoding="ascii") as stream:
        for start in (0, 16, 47, LINES - K):
            print(f"@{start:x}", file=stream)
            for row in range(start, start + K):
                data = bytes([0, 1, 127, 128, 255]) + rng.randbytes(LINE - 5)
                spm[row * LINE:(row + 1) * LINE] = data
                print(data[::-1].hex(), file=stream)

    init, add, store = OP["mma_s8_init"], OP["mma_s8_add"], OP["store_i32"]
    # Expected status comes from the contract, never from the unit under test.
    cases = [
        (encode(add), "uninitialized"), (encode(store), "uninitialized"),
        (encode(0xff), "illegal"), (encode(init, slot=1), "illegal"),
        (encode(init) | (1 << 11), "illegal"), (encode(init) | (1 << 31), "illegal"),
        (encode(init) | (1 << 47), "illegal"), (encode(store, y=1), "illegal"),
        (encode(store, 32513), "bounds"), (encode(init, 32753), "bounds"),
        (encode(init, 0, 32753), "bounds"), (encode(init, 0, 16), "ok"),
        (encode(store, 256), "ok"), (encode(add, 47, LINES - K), "ok"),
        (encode(init, 32767), "bounds"), (encode(store, 512), "ok"),
        (encode(init, 16, 16), "ok"), (encode(store, 32512), "ok"),
        (encode(init, 0, 16), "abort"), (encode(store, 256), "uninitialized"),
        (encode(init, 47, 0), "ok"), (encode(store, 0), "ok"),
        (encode(init, 0, 16), "ok"), (encode(store, 256), "ok"),
    ]
    with open("vectors.txt", "w", encoding="ascii") as vectors:
        for index, (word, expected) in enumerate(cases):
            if expected == "abort":
                model.ctm_reset(ct.byref(state))
                print(f"{word:016x} 4 0 0", file=vectors)
                continue
            op = word & 255
            x, y = (word >> 16) & 0x7fff, (word >> 32) & 0x7fff
            before = bytes(state), bytes(spm)
            result = model.ctm_step(ct.byref(state), word, spm)
            if result != STATUS[expected]:
                raise RuntimeError(f"Case {index}: expected {expected}, C returned {result}")
            reads = K if result == 0 and op != store else 0
            writes = M * N * 4 // LINE if result == 0 and op == store else 0
            print(f"{word:016x} {result} {reads} {writes}", file=vectors)
            if result:
                if before != (bytes(state), bytes(spm)):
                    raise RuntimeError("Rejected operation modified architectural state")
            elif reads:
                a = struct.unpack_from(f"{K*M}b", before[1], x * LINE)
                b = struct.unpack_from(f"{K*N}b", before[1], y * LINE)
                if op == init:
                    reference = [0] * (M * N)
                for k in range(K):
                    for j in range(N):
                        for i in range(M):
                            reference[i*N+j] += a[k*M+i] * b[k*N+j]
                if list(state.tile) != [v % 2**32 for v in reference] or bytes(spm) != before[1]:
                    raise RuntimeError(f"Independent outer-product mismatch at case {index}")
            else:
                payload = struct.pack(f"<{M*N}I", *(v % 2**32 for v in reference))
                offset = x * LINE
                wanted = before[1][:offset] + payload + before[1][offset + len(payload):]
                if before[0] != bytes(state) or bytes(spm) != wanted:
                    raise RuntimeError(f"Store mismatch at case {index}")
                for pos in range(0, len(payload), LINE):
                    print(payload[pos:pos+LINE][::-1].hex(), file=vectors)
    print(f"C-model PASS: {len(cases)} cases including reset, scalar cross-check", flush=True)


def run(args, cwd):
    subprocess.run(args, cwd=cwd, check=True, timeout=120)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--zig", action="store_true", help="use python -m ziglang cc")
    parser.add_argument("--c-only", action="store_true",
                        help="compare C against Python without requiring the RTL simulator")
    parser.add_argument("--iverilog-bin", type=Path, help="directory containing iverilog and vvp")
    parser.add_argument("--generate", type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.generate:
        generate(args.generate)
        return
    cc = [sys.executable, "-m", "ziglang", "cc"] if args.zig else [os.getenv("CC", "cc")]
    flags = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-shared"]
    flags += ["-Wl,--export-all-symbols"] if os.name == "nt" else ["-fPIC"]
    tools = args.iverilog_bin.resolve() if args.iverilog_bin else Path()
    with tempfile.TemporaryDirectory(prefix="ctm-") as temp:
        work = Path(temp)
        lib = work / ("ctm.dll" if os.name == "nt" else "ctm.so")
        run([*cc, *flags, "-Imodel/cmodel/include", "model/cmodel/src/compute/matrix/ctm.c",
             "-o", lib], ROOT)
        # A child owns the DLL so Windows can release it before temporary cleanup.
        run([sys.executable, Path(__file__).resolve(), "--generate", lib], work)
        if args.c_only:
            return
        run([tools / "iverilog", "-g2012", "-Wall", "-s", "ctm_tb", "-o", work / "sim",
             "rtl/compute/matrix/ctm_g0.sv", "verification/directed/ctm_tb.sv"], ROOT)
        run([tools / "vvp", "sim"], work)


if __name__ == "__main__":
    main()
