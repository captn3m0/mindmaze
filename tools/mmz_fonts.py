"""Rasterise the Fraktur TTF into Playdate bitmap fonts (.fnt plus table PNG)."""
import io
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFont

BODY_SIZE, BODY_THRESH = 18, 100
INITIAL_SIZE, INITIAL_THRESH = 54, 128
COLS = 16
EXTRA = "\u2018\u2019\u201c\u201d\u2026\u2013\u2014"


def body_chars():
    return [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xC0, 0x100) if c != 0xD7 and c != 0xF7] + list(EXTRA)


def initial_chars():
    return [" "] + [chr(c) for c in range(ord("A"), ord("Z") + 1)]


def _glyphs(ttf, size, thresh, chars, pad):
    font = ImageFont.truetype(ttf, size)
    asc, desc = font.getmetrics()
    h = asc + desc + pad
    out = []
    for ch in chars:
        adv = font.getlength(ch)
        im = Image.new("L", (int(adv) + size, h), 0)
        ImageDraw.Draw(im).text((size // 2, asc), ch, 255, font, anchor="ls")
        a = np.asarray(im) >= thresh
        cols = np.where(a.any(0))[0]
        if len(cols):
            x0, x1 = cols[0], cols[-1] + 1
            bits = a[:, x0:x1]
            lead = x0 - size // 2
        else:
            bits, lead = a[:, :0], 0
        out.append((ch, bits, lead, adv))
    return out, h


def _font(ttf, size, thresh, chars, pad=0, tracking=1, gap=1):
    gl, h = _glyphs(ttf, size, thresh, chars, pad)
    cells, advs = [], []
    for ch, bits, lead, adv in gl:
        left = max(0, -lead)
        w = bits.shape[1]
        a = max(int(round(adv)), left + w) + gap if ch != " " else max(3, int(round(adv)))
        cells.append((bits, left))
        advs.append(a)
    cw = max([b.shape[1] + l for b, l in cells] + [1])
    rows = math.ceil(len(chars) / COLS)
    img = np.zeros((rows * h, COLS * cw, 4), np.uint8)
    for i, (bits, left) in enumerate(cells):
        y, x = (i // COLS) * h, (i % COLS) * cw + left
        sub = img[y:y + h, x:x + bits.shape[1]]
        sub[bits[:h]] = (0, 0, 0, 255)
    buf = io.BytesIO()
    Image.fromarray(img, "RGBA").save(buf, "PNG", optimize=True)
    lines = [f"tracking={tracking}", ""]
    for ch, a in zip(chars, advs):
        lines.append(f"{'space' if ch == ' ' else ch}\t{a}")
    return "\n".join(lines) + "\n", buf.getvalue(), (cw, h), len(chars)


def build(ttf_path):
    files, info = {}, {}
    for name, size, thresh, chars in (("Fraktur-Initial", INITIAL_SIZE, INITIAL_THRESH, initial_chars()),):
        fnt, png, cell, n = _font(ttf_path, size, thresh, chars, tracking=0, gap=0 if name == "Fraktur-Body" else 1)
        files[f"fonts/{name}.fnt"] = fnt.encode("utf-8")
        files[f"fonts/{name}-table-{cell[0]}-{cell[1]}.png"] = png
        info[name] = (size, cell, n)
    return files, info
