#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# ///
"""Dump a pack's data/game.bin and summarise its text files and data/questions.csv."""
import collections
import csv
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
    n = r.u("H")
    print(f"items: {n}")
    for i in range(n):
        nm = r.raw(r.u("B")).decode("utf-8")
        x, y, hl, ht, hr, hb = r.u("6h")
        masked, zones, cid, fl = r.u("B7sHH")
        print(f"  {i:2d} {nm:9s} pos=({x},{y}) hot=({hl},{ht},{hr},{hb}) masked={masked} "
              f"zones={list(zones)} click={cid} flags={fl:#x}")
    ng = r.u("H")
    names = "doors floors ceilings walls characters furniture".split()
    print(f"groups: {ng}")
    for i in range(ng):
        f, c = r.u("HH")
        print(f"  {names[i]}: first={f} count={c}")
    print(f"(consumed {r.o} of {len(r.d)} bytes)")


def texts(root):
    d = os.path.join(root, "data")
    with open(os.path.join(d, "ui.txt"), encoding="utf-8-sig") as f:
        print(f"== ui.txt: {sum(1 for ln in f if '=' in ln)} strings")
    sp = sorted(os.listdir(os.path.join(d, "speech"))) if os.path.isdir(os.path.join(d, "speech")) else []
    lines = [open(os.path.join(d, "speech", n), encoding="utf-8-sig").read().strip().split("\n\n") for n in sp]
    print(f"== speech/: {len(sp)} files, {sum(map(len, lines))} lines")
    with open(os.path.join(d, "story.txt"), encoding="utf-8-sig") as f:
        print(f"== story.txt: pages {' '.join(ln.strip()[1:-1] for ln in f if ln.startswith('['))}")


def questions(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        head = f.readline()
        f.seek(0)
        rows = list(csv.reader(f, delimiter=max(",;\t", key=head.count)))
    print(f"== questions.csv columns: {', '.join(rows[0])}")
    rows = [r for r in rows[1:] if len(r) >= 7]
    counts = collections.Counter((r[0], r[1]) for r in rows)
    print(f"questions: {len(rows)} in {len(counts)} buckets")
    for (cat, lv), c in counts.items():
        print(f"  {cat}, level {lv}: {c}")
    for r in rows[:2] + rows[-2:]:
        print(f"  sample {r[0]}, level {r[1]}: {short(r[2], 90)}")
        print(f"    answer: {short(r[3])} | wrong: {short(r[4], 30)}; {short(r[5], 30)}; {short(r[6], 30)}")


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
    texts(root)
    print()
    questions(os.path.join(root, "data", "questions.csv"))
    print()
    listing(root)


if __name__ == "__main__":
    main()
