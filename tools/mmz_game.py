"""Build data/items.csv, the text files and data/questions.csv from the CD files."""
import csv
import html
import io
import re
import struct
from pe import PE
import rsrc

UI_IDS = range(0x7149, 0x7180)
CATEGORIES = ("Physical Science and Technology", "Life Science", "Geography", "History", "Social Science",
              "Religion and Philosophy", "Art, Language, and Literature", "Performing Arts",
              "Sports, Hobbies, and Pets")
ENTITIES = {"cbreve": "\u010d", "sbreve": "\u0161", "zbreve": "\u017e", "obreve": "\u014f", "Hcedil": "\u1e28"}
MESSAGE_KEYS = (0x51D2B8, 0x51EFA0, 0x51EF80)
FIRST_SPEAKER, NSPEAKERS = 7, 23


def dec(b):
    return "".join(bytes([c]).decode("cp1252", "ignore") or chr(c) for c in b)


def rnd(v, s):
    return int(v * s + 0.5) if v >= 0 else -int(-v * s + 0.5)


def _cstr(p, va):
    raw = p.d[p.off(va):]
    s = dec(raw[:raw.index(b"\0")])
    # verses in releases after 96 spell out their line breaks
    return html.unescape(s.replace("\r\n", "\n").replace("\\n", "\n"))


def _ptr_list(p, va, n):
    return [p.u32(va + 4 * i) for i in range(n)]


def _i32(p, va):
    return struct.unpack("<i", struct.pack("<I", p.u32(va)))[0]


ITEM_HEADER = ("group", "name", "x", "y", "left", "top", "right", "bottom", "zones", "click", "flags")
GROUPS = ("doors", "floors", "ceilings", "walls", "characters", "furniture")


def build_items(exe_bytes, scale, rel):
    p = PE.from_bytes(exe_bytes)
    f = io.StringIO()
    w = csv.writer(f, lineterminator="\r\n")
    w.writerow(ITEM_HEADER)
    groups = zip(GROUPS, _ptr_list(p, rel.groups, 6), _ptr_list(p, rel.groups + 24, 6))
    for group, first, count in groups:
        for i in range((first - rel.items) // 56, (first - rel.items) // 56 + count):
            a = rel.items + 56 * i
            name = _cstr(p, p.u32(a))
            if name.upper().endswith((".DI$", ".DIB")):
                name = name[:-4]
            zones = p.d[p.off(a + 40):p.off(a + 40) + 7]
            ident = p.u32(a + 48)
            w.writerow([group, name] + [rnd(_i32(p, a + k), scale) for k in (4, 8, 20, 24, 28, 32)]
                       + [" ".join(str(z) for z in range(7) if zones[z]), ident >> 16, ident & 0xFFFF])
    return f.getvalue().encode("utf-8-sig")


def _story_text(t):
    return "\n\n".join("*%s*" % q[1:] if q[:1] == "\x01" else q for q in t.split("\n\n"))


def build_texts(exe_bytes, rel, strings_bytes=None, pages=None):
    p = PE.from_bytes(exe_bytes)
    res = rsrc.strings(PE.from_bytes(strings_bytes) if strings_bytes else p)
    ui = ["%x = %s" % (i, res[i].replace("\r\n", "\n")) for i in UI_IDS if i in res]
    ui += ["%x = %s" % (k, _cstr(p, va)) for k, va in zip(MESSAGE_KEYS, rel.messages)]
    out = {"data/ui.txt": "\n".join(ui) + "\n"}
    for sid in range(FIRST_SPEAKER, FIRST_SPEAKER + NSPEAKERS):
        base, n = p.u32(rel.speech + 4 * sid), p.u32(rel.counts + 4 * sid)
        lines = [_cstr(p, q) for q in _ptr_list(p, base, n)]
        out["data/speech/%02d.txt" % sid] = "\n\n".join(lines) + "\n"
    story = ["[%s]\n%s\n" % (n, _story_text(t)) for n, t in (pages or {}).items() if t]
    out["data/story.txt"] = "\n".join(story)
    return {k: v.encode("utf-8") for k, v in out.items()}


QUESTION_HEADER = ("category", "level", "question", "answer", "wrong1", "wrong2", "wrong3")


def _layout(db, o, ref):
    n = struct.unpack_from("<I", db, o + 4)[0]
    parts = [db[o + 8:o + 8 + n]]
    o += 8 + n
    for _ in range(4):
        ln = db[o]
        parts.append(db[o + 1:o + 1 + ln])
        o += 1 + ln + ref
    return [p.split(b"\0", 1)[0] for p in parts], o


def plain(s):
    for name, char in ENTITIES.items():
        s = s.replace("&%s;" % name, char)
    s = re.sub(r"</?(?:sub|sup|i|it|sc|scp|scap|date|dyear)/?>", "", s)
    return html.unescape(s).replace("\xa0", " ").strip()


def read_questions(db, idx):
    counts = struct.unpack_from("<36I", idx, 0)
    offs = struct.unpack_from("<%dI" % (2 * sum(counts)), idx, 144)[1::2]
    first, second = sorted(offs)[:2]
    ref = next(r for r in (4, 6) if _layout(db, first, r)[1] == second)
    raw = [_layout(db, o, ref)[0] for o in offs]
    # 97 to 2002 are Windows-1252, the others code page 437
    text = b"".join(p for parts in raw for p in parts)
    enc = "cp1252" if text.count(b"\xe9") > text.count(b"\x82") else "cp437"
    rows, pos = [], 0
    for b, c in enumerate(counts):
        for parts in raw[pos:pos + c]:
            rows.append([CATEGORIES[b // 4], b % 4 + 1]
                        + [plain(p.decode(enc, "replace")) for p in parts])
        pos += c
    return rows


def build_questions(db, idx):
    return write_csv(read_questions(db, idx))


def write_csv(rows, header=QUESTION_HEADER):
    f = io.StringIO()
    w = csv.writer(f, lineterminator="\r\n")
    w.writerow(header)
    w.writerows(rows)
    return f.getvalue().encode("utf-8-sig")
