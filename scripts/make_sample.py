"""Generate a small deterministic ChampSim-format fixture, including call/return records."""
import argparse
import gzip
from pathlib import Path
import struct


def record(pc, kind="op", taken=False):
    regs = {
        "op": ((), ()), "cond": ((26,), (26,25)), "jump": ((26,), (26,)),
        "call": ((6,26), (6,26)), "ret": ((6,26), (6,)),
    }
    dst, src = regs[kind]
    b = bytearray(64)
    struct.pack_into("<QBB", b, 0, pc, kind != "op", taken)
    b[10:10+len(dst)] = bytes(dst)
    b[12:12+len(src)] = bytes(src)
    return b


def write_sample(path):
    with path.open("wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as out:
        for i in range(1024):
            out.write(record(0x1000+(i%8)*16,"call",True))
            out.write(record(0x2000))
            out.write(record(0x2004,"cond",i%7!=0))
            out.write(record(0x2030 if i%7!=0 else 0x2008))
            out.write(record(0x2034,"cond",bool((i ^ (i>>3)) & 1)))
            out.write(record(0x2040 if (i ^ (i>>3)) & 1 else 0x2038,"ret",True))
        out.write(record(0x1004))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path)
    write_sample(p.parse_args().output)
