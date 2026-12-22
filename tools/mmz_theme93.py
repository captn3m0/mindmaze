"""Room art, layout and music of the 1993 MindMaze, fitted into the 636x301 scene of the pack."""
import csv
import io
import os
import struct

import numpy as np
from PIL import Image

import mmz_game as game
import mmz_img as img

SRC = "93/cd/ENCYC/MM/VBEXE"
SCENE = (636, 301)
S = SCENE[0] / 465
TOP = round((SCENE[1] - 185 * S) / 2)
# (bitmap, speaker id of the nearest character in the later game)
CHARACTERS = [(10, 11), (11, 12), (12, 13), (13, 14), (14, 27), (15, 18), (16, 21), (17, 9), (18, 25),
              (19, 8), (20, 17), (21, 20), (22, 16), (23, 28), (24, 19), (26, 24), (27, 7)]
FURNITURE = [(150, 104, 57), (151, 104, 57), (152, 52, 57), (153, 52, 57), (154, 80, 150)]
MUSIC = {"INTRO": "GYPSY", "BGLOOP1": "ARPEG", "BGLOOP2": "MALAG", "BGLOOP3": "WHIDBY", "QUESTION": "PRELRCH"}
NPAINTINGS = 27
# last bitmap id of each category's paintings, and the click id of that subject in the later game
SUBJECTS = [(216, 33), (229, 31), (243, 32), (254, 39), (272, 34), (282, 35), (303, 36), (311, 37), (324, 38)]


def bitmaps(dll):
    """RT_BITMAP resources of a 16-bit NE file, as {id: RGB image}."""
    ne = struct.unpack_from("<I", dll, 0x3C)[0]
    at = ne + struct.unpack_from("<H", dll, ne + 0x24)[0]
    shift = struct.unpack_from("<H", dll, at)[0]
    at += 2
    out = {}
    while kind := struct.unpack_from("<H", dll, at)[0]:
        count = struct.unpack_from("<H", dll, at + 2)[0]
        at += 8
        for _ in range(count):
            off, size, _, ident = struct.unpack_from("<4H", dll, at)
            at += 12
            if kind == 0x8002:
                dib = dll[off << shift:(off + size) << shift]
                head, bpp, used = struct.unpack_from("<I10xH16xI", dib)
                bits = 14 + head + 4 * (used or (1 << bpp if bpp <= 8 else 0))
                bmp = struct.pack("<2sIHHI", b"BM", 14 + len(dib), 0, 0, bits) + dib
                out[ident & 0x7FFF] = Image.open(io.BytesIO(bmp)).convert("RGB")
    return out


def _solid(im):
    return im.convert("RGBA")


def _masked(im):
    w = im.width // 2
    art = im.crop((0, 0, w, im.height)).convert("RGBA")
    art.putalpha(im.crop((w, 0, 2 * w, im.height)).convert("L").point(lambda v: 255 if v < 128 else 0))
    return art


def _scale(art, size):
    big = art.resize((art.width * 4, art.height * 4), Image.NEAREST)
    a = np.array(big.resize(size, Image.BOX))
    a[..., 3] = np.where(a[..., 3] >= 128, 255, 0)
    return a


def _fit(art):
    return _scale(art, (max(1, round(art.width * S)), max(1, round(art.height * S))))


def _frame(layers, fill):
    canvas = Image.new("RGBA", (465, 185), fill)
    for art, pos in layers:
        canvas.alpha_composite(art, pos)
    out = np.zeros((SCENE[1], SCENE[0], 4), np.uint8)
    out[..., 3] = fill[3]
    h = round(185 * S)
    out[TOP:TOP + h] = _scale(canvas, (SCENE[0], h))
    return out


def build(banks, web):
    """Return {pack path: bytes} for the theme, or nothing when the 1993 files are absent."""
    path = os.path.join(banks, SRC, "GAMEUTIL.DLL")
    if not os.path.isfile(path):
        return {}
    with open(path, "rb") as f:
        bmp = bitmaps(f.read())
    out, rows = {}, []

    def save(name, rgba):
        if web:
            buf = io.BytesIO()
            Image.fromarray(rgba, "RGBA").save(buf, "PNG", optimize=True)
            out[f"img/{name}.png"] = buf.getvalue()
        else:
            out[f"img/{name}.bmp"] = img.bmp32(rgba)

    def item(group, name, x, y, hot=None, zones="", click=0):
        rows.append([group, name, x, y, *(hot or (0, 0, 0, 0)), zones, click, 0])

    def sprite(group, name, art, x, y, zones="", click=0, hot=True):
        rgba = _fit(art)
        save(name, rgba)
        rect = (0, 0, rgba.shape[1], rgba.shape[0]) if hot else None
        item(group, name, round(x * S), TOP + round(y * S), rect, zones, click)

    side = _masked(bmp[140])
    ahead = _masked(bmp[130])
    sprite("doors", "93-NDOOR", ahead, 186, 0, click=0)
    sprite("doors", "93-SDOOR", _solid(bmp[145]), 216, 152, click=1, hot=False)
    sprite("doors", "93-DOORRT", side.transpose(Image.FLIP_LEFT_RIGHT), 465 - side.width, 0, click=2)
    sprite("doors", "93-DOORLT", side, 0, 0, click=3)
    sprite("doors", "93-DOORTOW", _masked(bmp[132]), 186, 0, click=4)
    for k in range(5):
        save(f"93-FLOOR{k}", _fit(_solid(bmp[100 + k])))
        item("floors", f"93-FLOOR{k}", 0, TOP + round(118 * S))
        save(f"93-WALL{k}", _frame([(_solid(bmp[110 + k]), (0, 0))], (0, 0, 0, 255)))
        item("walls", f"93-WALL{k}", 0, 0)
        half = _masked(bmp[120 + k])
        both = [(half, (0, 0)), (half.transpose(Image.FLIP_LEFT_RIGHT), (465 - half.width, 0))]
        save(f"93-SIDE{k}", _frame(both, (0, 0, 0, 0)))
        item("ceilings", f"93-SIDE{k}", 0, 0)
    for n, speaker in CHARACTERS:
        art = _masked(bmp[n])
        for tag, centre, zone in (("L", 116, "4"), ("R", 347, "5")):
            shown = art if tag == "L" else art.transpose(Image.FLIP_LEFT_RIGHT)
            x = max(0, min(465 - art.width, centre - art.width // 2))
            sprite("characters", f"93-C{n}{tag}", shown, x, max(0, 185 - art.height), zone, speaker)
    for n, x, y in FURNITURE:
        art = _solid(bmp[n]) if n == 150 and bmp[n].width < 100 else _masked(bmp[n])
        for tag, zone in (("L", "1 4"), ("R", "1 5")):
            shown = art if tag == "L" else art.transpose(Image.FLIP_LEFT_RIGHT)
            sprite("furniture", f"93-F{n}{tag}", shown, x if tag == "L" else 465 - x - art.width, y, zone, hot=False)
    ids = sorted(i for i in bmp if 200 < i < 400)
    for k in range(2 * NPAINTINGS):
        n = ids[k * len(ids) // (2 * NPAINTINGS)]
        x, zone = (98, "1 2") if k % 2 == 0 else (284, "1 3")
        sprite("furniture", f"93-P{n}", _solid(bmp[n]), x, 7, zone, next(c for last, c in SUBJECTS if n <= last))

    f = io.StringIO()
    w = csv.writer(f, lineterminator="\r\n")
    w.writerow(game.ITEM_HEADER)
    w.writerows(rows)
    out["data/items93.csv"] = f.getvalue().encode("utf-8-sig")
    return out


def midis(banks):
    """The (track name, MIDI bytes) pairs that replace the later game's music."""
    out = []
    for track, name in MUSIC.items():
        path = os.path.join(banks, SRC, f"{name}.MID")
        if os.path.isfile(path):
            with open(path, "rb") as f:
                out.append((f"93-{track}", f.read()))
    return out
