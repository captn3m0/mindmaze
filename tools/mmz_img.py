"""Image conversion: KWAJ BMP to colour BMP or dithered 1-bit PNG."""
import io
import struct
import numpy as np
from PIL import Image, ImageFilter
import kwaj
import rsrc
from pe import PE

PAGES = {"OPEN1", "OPEN2", "END1", "END2", "END3", "END4", "END5", "END6"}
SCREENS = {"TITLESCR", "LOGONSCR"}
GAMMA, CONTRAST, SHARP = 0.9, 1.25, 0


def scale_for(name, mono):
    if not mono:
        return 1.0
    if name in SCREENS:
        return 240 / 437
    if name in PAGES:
        return 400 / 436
    return 400 / 636


def load(blob):
    im = Image.open(io.BytesIO(kwaj.unpack(blob))).convert("RGB")
    a = np.asarray(im)
    mask = ~((a[..., 0] == 0) & (a[..., 1] == 255) & (a[..., 2] == 255))
    return a, mask


def _resize(plane, size):
    return np.asarray(Image.fromarray(plane.astype(np.float32), "F").resize(size, Image.LANCZOS))


def scale(rgb, mask, s):
    h, w = mask.shape
    size = (max(1, int(w * s + 0.5)), max(1, int(h * s + 0.5)))
    if size == (w, h):
        return rgb, mask
    m = mask.astype(np.float32)
    ms = _resize(m, size)
    out = np.zeros((size[1], size[0], 3), np.float32)
    for c in range(3):
        num = _resize(rgb[..., c] * m, size)
        out[..., c] = np.where(ms > 1e-3, num / np.maximum(ms, 1e-3), 0)
    return np.clip(out + 0.5, 0, 255).astype(np.uint8), ms >= 0.5


def tone(luma):
    x = np.clip(luma / 255.0, 0, 1) ** GAMMA
    return np.clip((x - 0.5) * CONTRAST + 0.5, 0, 1) * 255.0


def atkinson(grey, mask):
    h, w = grey.shape
    buf = np.pad(grey.astype(np.float64), ((0, 2), (2, 2)))
    opq = np.pad(mask, ((0, 2), (2, 2)))
    out = np.zeros((h, w), bool)
    nb = ((0, 1), (0, 2), (1, -1), (1, 0), (1, 1), (2, 0))
    buf, opq = buf.tolist(), opq.tolist()
    for y in range(h):
        row, orow = buf[y], opq[y]
        for x in range(2, w + 2):
            if not orow[x]:
                continue
            old = row[x]
            new = 255.0 if old >= 128 else 0.0
            out[y, x - 2] = new > 0
            e = (old - new) / 8.0
            for dy, dx in nb:
                if opq[y + dy][x + dx]:
                    buf[y + dy][x + dx] += e
    return out


def fill(luma, mask, rounds=6):
    val, m = luma * mask, mask.astype(np.float32)
    for _ in range(rounds):
        acc = np.zeros_like(val)
        cnt = np.zeros_like(val)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            acc += np.roll(val, (dy, dx), (0, 1))
            cnt += np.roll(m, (dy, dx), (0, 1))
        new = (cnt > 0) & (m == 0)
        val = np.where(new, acc / np.maximum(cnt, 1), val)
        m = np.where(new, 1.0, m)
    return val


def to_mono(rgb, mask):
    f = rgb.astype(np.float32)
    luma = 0.299 * f[..., 0] + 0.587 * f[..., 1] + 0.114 * f[..., 2]
    if SHARP:
        g = Image.fromarray(np.clip(fill(luma, mask), 0, 255).astype(np.uint8), "L")
        luma = np.asarray(g.filter(ImageFilter.UnsharpMask(1.0, SHARP, 2)), np.float32)
    bits = atkinson(tone(luma), mask)
    la = np.zeros(mask.shape + (2,), np.uint8)
    la[..., 0] = np.where(bits, 255, 0)
    la[..., 1] = np.where(mask, 255, 0)
    return Image.fromarray(la, "LA")


def bmp32(rgba):
    h, w = rgba.shape[:2]
    px = np.ascontiguousarray(rgba[::-1, :, [2, 1, 0, 3]]).tobytes()
    hdr = struct.pack("<2sIHHI", b"BM", 14 + 108 + len(px), 0, 0, 14 + 108)
    v4 = struct.pack("<IiiHHIIiiII", 108, w, h, 1, 32, 3, len(px), 2835, 2835, 0, 0)
    v4 += struct.pack("<IIII", 0xFF0000, 0xFF00, 0xFF, 0xFF000000)
    v4 += struct.pack("<I", 0x57696E20) + bytes(48)
    return hdr + v4 + px


def app_icon(exe, png=False):
    """The 16x16 image of the Encarta program's first icon group, as (ext, data)."""
    res = rsrc.walk(PE.from_bytes(exe))
    images = {n: blob for t, n, blob in res if t == 3}
    group = next(blob for t, _, blob in res if t == 14)
    entries = [struct.unpack_from("<BBBBHHIH", group, 6 + 14 * i) for i in range(struct.unpack_from("<H", group, 4)[0])]
    best = max((e for e in entries if e[0] == 16), key=lambda e: e[5])
    blob = images[best[7]]
    ico = struct.pack("<3H4B2HII", 0, 1, 1, 16, 16, best[2], 0, 1, best[5], len(blob), 22) + blob
    rgba = np.asarray(Image.open(io.BytesIO(ico)).convert("RGBA"))
    if png:
        buf = io.BytesIO()
        Image.fromarray(rgba, "RGBA").save(buf, "PNG", optimize=True)
        return "png", buf.getvalue()
    return "bmp", bmp32(rgba)


def convert(name, blob, mono, png=False):
    rgb, mask = load(blob)
    rgb, mask = scale(rgb, mask, scale_for(name, mono))
    if mono:
        buf = io.BytesIO()
        to_mono(rgb, mask).save(buf, "PNG", optimize=True)
        return "png", buf.getvalue(), mask.shape[::-1]
    rgba = np.dstack([rgb, np.where(mask, 255, 0).astype(np.uint8)])
    if png:
        buf = io.BytesIO()
        Image.fromarray(rgba, "RGBA").save(buf, "PNG", optimize=True)
        return "png", buf.getvalue(), mask.shape[::-1]
    return "bmp", bmp32(rgba), mask.shape[::-1]
