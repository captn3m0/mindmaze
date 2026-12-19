#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# ///
"""Dump a pack's data/game.bin and data/questions.bin as readable text."""
import os
import struct
import sys


class R:
    def __init__(self, d):
        self.d, self.o = d, 0

    def u(self, fmt):
        v = struct.unpack_from("<" + fmt, self.d, self.o)
        self.o += struct.calcsize("<" + fmt)
        return v if len(v) > 1 else v[0]

    def raw(self, n):
        b = self.d[self.o:self.o + n]
        self.o += n
        return b


def short(s, n=60):
    s = s.replace("\n", "\\n")
    return s if len(s) <= n else s[:n] + "..."


def game(path):
    r = R(open(path, "rb").read())
    assert r.raw(4) == b"MMZG", "bad magic"
    ver, mono, sw, sh = r.u("HHHH")
    print(f"== game.bin version {ver} mono={mono} scene={sw}x{sh}")
    ns = r.u("H")
    S = [r.raw(r.u("H")).decode("utf-8") for _ in range(ns)]
    print(f"strings: {ns}")
    n = r.u("H")
    print(f"items: {n}")
    for i in range(n):
        nm, x, y, hl, ht, hr, hb = r.u("H6h")
        masked, zones, cid, fl = r.u("B7sHH")
        print(f"  {i:2d} {S[nm]:9s} pos=({x},{y}) hot=({hl},{ht},{hr},{hb}) masked={masked} "
              f"zones={list(zones)} click={cid} flags={fl:#x}")
    ng = r.u("H")
    names = "doors floors ceilings walls characters furniture".split()
    print(f"groups: {ng}")
    for i in range(ng):
        f, c = r.u("HH")
        print(f"  {names[i]}: first={f} count={c}")
    na = r.u("H")
    print(f"awards: {na}")
    for _ in range(na):
        nm, im = r.u("HH")
        lo, hi = r.u("II")
        print(f"  {S[nm]!r} image={S[im]} {lo}-{hi}")
    first, nsp = r.u("HH")
    print(f"speakers: {nsp} (first id {first})")
    total = 0
    for k in range(nsp):
        cnt = r.u("H")
        lines = [S[r.u("H")] for _ in range(cnt)]
        total += cnt
        print(f"  id {first + k}: {cnt} lines; first: {short(lines[0]) if lines else ''}")
    print(f"  total lines: {total}")
    nui = r.u("H")
    print(f"ui strings: {nui}")
    for _ in range(nui):
        rid, s = r.u("HH")
        print(f"  {rid:#06x} {short(S[s], 70)}")
    nc = r.u("H")
    print(f"categories: {nc}")
    for k in range(nc):
        print(f"  {k}: {S[r.u('H')]}")
    for label in ("opening pages", "ending pages", "sounds"):
        c = r.u("H")
        print(f"{label}: {c}")
        print("  " + " ".join(S[r.u("H")] for _ in range(c)))
    if r.o < len(r.d):
        ne = r.u("H")
        print(f"extra strings: {ne}")
        for _ in range(ne):
            va, si = r.u("IH")
            print(f"  {va:#x} {short(S[si], 70)}")
    if r.o < len(r.d):
        npg = r.u("H")
        print(f"story page text: {npg}")
        for _ in range(npg):
            nm, tx = r.u("HH")
            print(f"--- {S[nm]}\n" + "\n\n".join(("[bold] " + q[1:] if q[:1] == "\x01" else q) for q in S[tx].split("\n\n")))
    print(f"(consumed {r.o} of {len(r.d)} bytes)")


def questions(path):
    r = R(open(path, "rb").read())
    assert r.raw(4) == b"MMZQ", "bad magic"
    ver, nc, nl, _pad = r.u("HHHH")
    nids = r.u("I")
    counts = r.u("36I")
    print(f"== questions.bin version {ver} categories={nc} levels={nl} nids={nids}")
    print(f"questions: {sum(counts)} in {len(counts)} buckets")
    ids = []
    for c in counts:
        ids.append(list(r.u(f"{c}H")) if c > 1 else ([r.u("H")] if c else []))
    for b, c in enumerate(counts):
        print(f"  bucket {b:2d} (cat {b // 4} level {b % 4}): {c}")
    offs = r.u(f"{nids}I")
    nrec = r.u("I")
    base = r.o

    def rec(qid):
        o = base + offs[qid]
        typ = r.d[o]
        o += 1
        out = []
        for _ in range(5):
            ln = struct.unpack_from("<H", r.d, o)[0]
            out.append(r.d[o + 2:o + 2 + ln].decode("utf-8"))
            o += 2 + ln
        return typ, out

    for b in (0, 13, 35):
        for qid in ids[b][:2]:
            typ, t = rec(qid)
            print(f"  sample id {qid} bucket {b} type {typ}: {short(t[0], 90)}")
            print(f"    correct: {short(t[1])} | wrong: {short(t[2], 30)}; {short(t[3], 30)}; {short(t[4], 30)}")
    print(f"record bytes: {nrec}")


def wav_info(path):
    d = open(path, "rb").read()
    o, fmt, nsamp, data = 12, None, None, 0
    while o + 8 <= len(d):
        cid, ln = d[o:o + 4], struct.unpack_from("<I", d, o + 4)[0]
        if cid == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", d, o + 8)
        elif cid == b"fact":
            nsamp = struct.unpack_from("<I", d, o + 8)[0]
        elif cid == b"data":
            data = ln
        o += 8 + ln + (ln & 1)
    tag, ch, rate, _br, align, bits = fmt
    if nsamp is None:
        nsamp = data // (ch * bits // 8)
    return f"tag={tag} ch={ch} rate={rate} bits={bits} samples={nsamp} secs={nsamp / rate:.3f}"


def listing(root):
    for sub in ("img", "snd", "mus", "mid"):
        d = os.path.join(root, sub)
        if not os.path.isdir(d):
            continue
        fs = sorted(os.listdir(d))
        size = sum(os.path.getsize(os.path.join(d, f)) for f in fs)
        print(f"{sub}/: {len(fs)} files, {size} bytes")
        if sub in ("snd", "mus"):
            for f in fs:
                print(f"  {f:14s} {wav_info(os.path.join(d, f))}")


def main():
    root = sys.argv[1]
    game(os.path.join(root, "data", "game.bin"))
    print()
    questions(os.path.join(root, "data", "questions.bin"))
    print()
    listing(root)


if __name__ == "__main__":
    main()
