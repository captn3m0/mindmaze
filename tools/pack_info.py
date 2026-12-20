#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# ///
"""Summarise a pack's data files: items.csv, the text files and questions.csv."""
import collections
import csv
import os
import struct
import sys


def short(s, n=60):
    s = s.replace("\n", "\\n")
    return s if len(s) <= n else s[:n] + "..."


def items(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        rows = list(csv.reader(f))
    print(f"== items.csv columns: {', '.join(rows[0])}")
    groups = collections.Counter(r[0] for r in rows[1:] if r)
    print(f"items: {sum(groups.values())} in " + ", ".join(f"{g} {n}" for g, n in groups.items()))
    for r in rows[1:]:
        print("  " + " ".join(f"{v:>9s}" for v in r))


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
    items(os.path.join(root, "data", "items.csv"))
    texts(root)
    print()
    questions(os.path.join(root, "data", "questions.csv"))
    print()
    listing(root)


if __name__ == "__main__":
    main()
