"""Build data/game.bin, the text files and data/questions.csv from the CD files."""
import csv
import io
import struct
from pe import PE
import rsrc

ITEMS, NITEMS = 0x51D600, 72
UI_IDS = range(0x7149, 0x7180)
CAT_IDS = (0x715A, 0x7157, 0x7158, 0x7159, 0x715B, 0x715C, 0x715D, 0x715E, 0x715F)
MESSAGE_VAS = (0x51D2B8, 0x51EFA0, 0x51EF80)
FIRST_SPEAKER, NSPEAKERS = 7, 23
SCENE = (636, 301)


def dec(b):
    return "".join(bytes([c]).decode("cp1252", "ignore") or chr(c) for c in b)


def rnd(v, s):
    return int(v * s + 0.5) if v >= 0 else -int(-v * s + 0.5)


def _cstr(p, va):
    raw = p.d[p.off(va):]
    s = dec(raw[:raw.index(b"\0")])
    return s.replace("\r\n", "\n")


def _ptr_list(p, va, n):
    return [p.u32(va + 4 * i) for i in range(n)]


def _i32(p, va):
    return struct.unpack("<i", struct.pack("<I", p.u32(va)))[0]


def build_game(exe_bytes, mono, scale):
    p = PE.from_bytes(exe_bytes)
    out = bytearray(b"MMZG")
    out += struct.pack("<4H", 2, 1 if mono else 0, rnd(SCENE[0], scale), rnd(SCENE[1], scale))
    out += struct.pack("<H", NITEMS)
    for i in range(NITEMS):
        a = ITEMS + 56 * i
        name = _cstr(p, p.u32(a))
        if name.upper().endswith(".DI$"):
            name = name[:-4]
        x, y = (_i32(p, a + 4 + 4 * k) for k in (0, 1))
        hot = [rnd(_i32(p, a + 20 + 4 * k), scale) for k in range(4)]
        zones = p.d[p.off(a + 40):p.off(a + 40) + 7]
        ident = p.u32(a + 48)
        nb = name.encode("utf-8")
        out += struct.pack("<B", len(nb)) + nb
        out += struct.pack("<6h", rnd(x, scale), rnd(y, scale), *hot)
        out += struct.pack("<B7sHH", p.u32(a + 36) & 0xFF, bytes(zones), ident >> 16, ident & 0xFFFF)
    gptr = _ptr_list(p, 0x51E5C0, 6)
    gcnt = _ptr_list(p, 0x51E5D8, 6)
    out += struct.pack("<H", len(gptr))
    for g, c in zip(gptr, gcnt):
        out += struct.pack("<HH", (g - ITEMS) // 56, c)
    return bytes(out)


def _story_text(t):
    return "\n\n".join("*%s*" % q[1:] if q[:1] == "\x01" else q for q in t.split("\n\n"))


def build_texts(exe_bytes, pages=None):
    p = PE.from_bytes(exe_bytes)
    res = rsrc.strings(p)
    ui = ["%x = %s" % (i, res[i].replace("\r\n", "\n")) for i in UI_IDS if i in res]
    ui += ["%x = %s" % (va, _cstr(p, va)) for va in MESSAGE_VAS]
    out = {"data/ui.txt": "\n".join(ui) + "\n"}
    for sid in range(FIRST_SPEAKER, FIRST_SPEAKER + NSPEAKERS):
        base, n = p.u32(0x529204 + 4 * sid), p.u32(0x529264 + 4 * sid)
        lines = [_cstr(p, q) for q in _ptr_list(p, base, n)]
        out["data/speech/%02d.txt" % sid] = "\n\n".join(lines) + "\n"
    story = ["[%s]\n%s\n" % (n, _story_text(t)) for n, t in (pages or {}).items() if t]
    out["data/story.txt"] = "\n".join(story)
    return {k: v.encode("utf-8") for k, v in out.items()}


QUESTION_HEADER = ("category", "level", "question", "answer", "wrong1", "wrong2", "wrong3")


def category_names(exe_bytes):
    res = rsrc.strings(PE.from_bytes(exe_bytes))
    return [res[i].replace("\r\n", "\n") for i in CAT_IDS]


def build_questions(db, idx, cats):
    counts = struct.unpack_from("<36I", idx, 0)
    offs = struct.unpack_from("<%dI" % (2 * sum(counts)), idx, 144)[1::2]
    f = io.StringIO()
    w = csv.writer(f, lineterminator="\r\n")
    w.writerow(QUESTION_HEADER)
    pos = 0
    for b, c in enumerate(counts):
        for doff in offs[pos:pos + c]:
            w.writerow([cats[b // 4], b % 4 + 1] + _question(db, doff))
        pos += c
    return f.getvalue().encode("utf-8-sig")


def _text(b):
    return b.split(b"\0", 1)[0].decode("cp437").strip()


def _question(db, o):
    n = struct.unpack_from("<I", db, o + 4)[0]
    o += 8
    parts = [_text(db[o:o + n])]
    o += n
    for _ in range(4):
        ln = db[o]
        parts.append(_text(db[o + 1:o + 1 + ln]))
        o += 1 + ln + 4
    return parts
