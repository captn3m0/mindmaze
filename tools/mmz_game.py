"""Build data/game.bin and data/questions.bin from the CD files."""
import struct
from pe import PE
import rsrc

ITEMS, NITEMS = 0x51D600, 72
UI_IDS = range(0x7149, 0x7180)
CAT_IDS = (0x715A, 0x7157, 0x7158, 0x7159, 0x715B, 0x715C, 0x715D, 0x715E, 0x715F)
SCENE = (636, 301)


def dec(b):
    return "".join(bytes([c]).decode("cp1252", "ignore") or chr(c) for c in b)


def rnd(v, s):
    return int(v * s + 0.5) if v >= 0 else -int(-v * s + 0.5)


class Strings:
    def __init__(self):
        self.list, self.idx = [], {}

    def add(self, s):
        if s not in self.idx:
            self.idx[s] = len(self.list)
            self.list.append(s)
        return self.idx[s]


def _cstr(p, va):
    raw = p.d[p.off(va):]
    s = dec(raw[:raw.index(b"\0")])
    return s.replace("\r\n", "\n")


def _ptr_list(p, va, n):
    return [p.u32(va + 4 * i) for i in range(n)]


EXTRA_VAS = (0x51D2B8, 0x51EFA0, 0x51EF80)


def build_game(exe_bytes, mono, scale, pages=None):
    p = PE.from_bytes(exe_bytes)
    st = Strings()
    out = bytearray()

    def u16(*v):
        out.extend(struct.pack("<%dH" % len(v), *v))

    items = []
    for i in range(NITEMS):
        a = ITEMS + 56 * i
        name = _cstr(p, p.u32(a))
        if name.upper().endswith(".DI$"):
            name = name[:-4]
        x, y = (struct.unpack("<i", struct.pack("<I", p.u32(a + 4 + 4 * k)))[0] for k in (0, 1))
        hot = [struct.unpack("<i", struct.pack("<I", p.u32(a + 20 + 4 * k)))[0] for k in range(4)]
        flag = p.u32(a + 36)
        zones = p.d[p.off(a + 40):p.off(a + 40) + 7]
        ident = p.u32(a + 48)
        items.append((st.add(name), rnd(x, scale), rnd(y, scale), [rnd(h, scale) for h in hot],
                      flag & 0xFF, zones, ident >> 16, ident & 0xFFFF))
    gptr = _ptr_list(p, 0x51E5C0, 6)
    gcnt = _ptr_list(p, 0x51E5D8, 6)
    groups = [((g - ITEMS) // 56, c) for g, c in zip(gptr, gcnt)]
    awards = []
    for i in range(6):
        a = 0x51E5F8 + 16 * i
        name, img = _cstr(p, p.u32(a)), _cstr(p, p.u32(a + 4))
        awards.append((st.add(name), st.add(img.rsplit(".", 1)[0]), p.u32(a + 8), p.u32(a + 12)))
    speakers = []
    for sid in range(7, 30):
        base, n = p.u32(0x529204 + 4 * sid), p.u32(0x529264 + 4 * sid)
        speakers.append([st.add(_cstr(p, q)) for q in _ptr_list(p, base, n)])
    res = rsrc.strings(p)
    ui = [(i, st.add(res[i].replace("\r\n", "\n"))) for i in UI_IDS if i in res]
    cats = [st.add(res[i].replace("\r\n", "\n")) for i in CAT_IDS]
    opening = [st.add(_cstr(p, q).rsplit(".", 1)[0]) for q in _ptr_list(p, 0x51EFE8, 2)]
    ending = [st.add(_cstr(p, q).rsplit(".", 1)[0]) for q in _ptr_list(p, 0x51EFF0, 6)]
    sounds = [st.add(_cstr(p, q).rsplit(".", 1)[0]) for q in _ptr_list(p, 0x51D330, 35)]
    extras = [(va, st.add(_cstr(p, va))) for va in EXTRA_VAS]

    pages = [(st.add(n), st.add(t)) for n, t in (pages or {}).items()]
    out += b"MMZG"
    u16(1, 1 if mono else 0, rnd(SCENE[0], scale), rnd(SCENE[1], scale), len(st.list))
    for s in st.list:
        b = s.encode("utf-8")
        u16(len(b))
        out += b
    u16(len(items))
    for nm, x, y, hot, masked, zones, cid, fl in items:
        out += struct.pack("<H6h", nm, x, y, *hot)
        out += struct.pack("<B7sHH", masked, bytes(zones), cid, fl)
    u16(len(groups))
    for f, c in groups:
        u16(f, c)
    u16(len(awards))
    for nm, im, lo, hi in awards:
        u16(nm, im)
        out += struct.pack("<II", lo, hi)
    u16(7, len(speakers))
    for sp in speakers:
        u16(len(sp), *sp)
    u16(len(ui))
    for rid, s in ui:
        u16(rid, s)
    u16(len(cats), *cats)
    u16(len(opening), *opening)
    u16(len(ending), *ending)
    u16(len(sounds), *sounds)
    u16(len(extras))
    for va, si in extras:
        out += struct.pack("<IH", va, si)
    u16(len(pages))
    for n, t in pages:
        u16(n, t)
    return bytes(out), {"items": items, "groups": groups}


def build_questions(db, idx):
    counts = struct.unpack_from("<36I", idx, 0)
    total = sum(counts)
    pairs = struct.unpack_from("<%dI" % (2 * total), idx, 144)
    buckets, pos = [], 0
    for c in counts:
        buckets.append(list(zip(pairs[pos * 2:(pos + c) * 2:2], pairs[pos * 2 + 1:(pos + c) * 2:2])))
        pos += c
    nids = max(pairs[0::2]) + 1
    offsets = [0xFFFFFFFF] * nids
    rec = bytearray()
    for b in buckets:
        for qid, doff in b:
            if offsets[qid] != 0xFFFFFFFF:
                continue
            offsets[qid] = len(rec)
            rec += _question(db, doff)
    out = bytearray(b"MMZQ")
    out += struct.pack("<HHHHI", 1, 9, 4, 0, nids)
    out += struct.pack("<36I", *counts)
    for b in buckets:
        out += struct.pack("<%dH" % len(b), *[q for q, _ in b])
    out += struct.pack("<%dI" % nids, *offsets)
    out += struct.pack("<I", len(rec)) + rec
    return bytes(out)


def _text(b):
    return dec(b).rstrip(" ").encode("utf-8")


def _question(db, o):
    typ, n = struct.unpack_from("<II", db, o)
    o += 8
    parts = [_text(db[o:o + n])]
    o += n
    for _ in range(4):
        ln = db[o]
        parts.append(_text(db[o + 1:o + 1 + ln]))
        o += 1 + ln + 4
    r = bytearray([typ & 0xFF])
    for t in parts[:5]:
        r += struct.pack("<H", len(t)) + t
    return bytes(r)
