#!/usr/bin/env -S uv run --script
"""Read the 1993 (MINDMAZE.QST/.IND) and 1994 (.DB/.IDX) question banks as CSV."""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mmz_game as game  # noqa: E402


def _rows(raw):
    text = b"".join(p for r in raw for p in r[2])
    enc = "cp1252" if text.count(b"\xe9") > text.count(b"\x82") else "cp437"
    return [[game.CATEGORIES[c], lv] + [game.plain(p.split(b"\0", 1)[0].decode(enc, "replace")) for p in parts]
            for c, lv, parts in raw]


def read_questions_1994(db, idx):
    counts = struct.unpack_from("<36H", idx, 0)
    offs = [struct.unpack_from("<I", idx, 74 + 6 * i)[0] for i in range(sum(counts))]
    raw, pos = [], 0
    for b, count in enumerate(counts):
        for o in offs[pos:pos + count]:
            n = struct.unpack_from("<H", db, o + 2)[0]
            parts, o = [db[o + 4:o + 4 + n]], o + 4 + n
            for _ in range(4):
                ln = db[o]
                parts.append(db[o + 1:o + 1 + ln])
                o += 5 + ln
            raw.append((b // 4, b % 4 + 1, parts))
        pos += count
    return _rows(raw)


def pools(ind):
    """Per record "back:size": the rows the 1993 game draws wrong answers from."""
    out = []
    for count in struct.unpack_from("<540I", ind, 180):
        out += [f"{i}:{max(count, 4)}" for i in range(count)]
    return out


def read_questions(qst, ind):
    words = struct.unpack_from("<%dI" % (len(ind) // 4), ind)
    total = sum(words[:9])
    offs = words[len(words) - total:]
    starts = [o - 1 for o in offs] + [len(qst)]
    raw = []
    for start, end in zip(starts, starts[1:]):
        cat, _topic, level, n = qst[start + 4:start + 8]
        p = start + 8 + n
        if p + 1 + qst[p] != end:
            raise ValueError(f"record at {start} does not end at {end}")
        raw.append((cat - 1, level, [qst[p + 1:end], qst[start + 8:p], b"", b"", b""]))
    rows = _rows(raw)
    for row in rows:
        row[2] = row[2][:1].upper() + row[2][1:]
    return rows


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("usage: mmz_1993.py MINDMAZE.QST|DB MINDMAZE.IND|IDX OUT.csv")
    read = read_questions if sys.argv[1].upper().endswith(".QST") else read_questions_1994
    rows = read(Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes())
    Path(sys.argv[3]).write_bytes(game.write_csv(rows))
    print(f"{len(rows)} questions")
