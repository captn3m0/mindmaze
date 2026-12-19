"""Read RT_STRING and other resources from a PE file."""
import struct
import sys
sys.path.insert(0, __file__.rsplit("/", 1)[0])
from pe import PE


def walk(p):
    rva_sec = [s for s in p.secs if s[0] == ".rsrc"][0]
    base_va, raw = rva_sec[1], rva_sec[3]
    d = p.d

    def dirents(off):
        named, ids = struct.unpack_from("<HH", d, raw + off + 12)
        for i in range(named + ids):
            name, ptr = struct.unpack_from("<II", d, raw + off + 16 + 8 * i)
            yield name, ptr

    out = []
    for tname, tptr in dirents(0):
        for nname, nptr in dirents(tptr & 0x7FFFFFFF):
            for lname, lptr in dirents(nptr & 0x7FFFFFFF):
                rva, size = struct.unpack_from("<II", d, raw + lptr)
                o = p.off(p.base + rva)
                out.append((tname, nname, d[o:o + size]))
    return out


def strings(p):
    res = {}
    for t, n, blob in walk(p):
        if t != 6:
            continue
        q = 0
        for i in range(16):
            ln = struct.unpack_from("<H", blob, q)[0]
            q += 2
            if ln:
                res[(n - 1) * 16 + i] = blob[q:q + 2 * ln].decode("utf-16-le")
            q += 2 * ln
    return res


if __name__ == "__main__":
    p = PE(sys.argv[1])
    for k, v in sorted(strings(p).items()):
        print(f"{k:#06x}\t{v!r}")
