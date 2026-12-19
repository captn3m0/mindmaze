"""Playdate launcher images (card, icon, launch image) built from TITLESCR."""
import io
import numpy as np
from PIL import Image, ImageFilter
import mmz_img as mi

CARD = (350, 155)
SCENE_BOX = (40, 22, 600, 212)
BANNER_BOX = (20, 376, 616, 432)


def _grey(im, size, box, gamma, contrast, sharp, thresh=False):
    c = im.crop(box).resize(size, Image.LANCZOS)
    g = np.asarray(c.convert("L"), np.float32)
    g = np.asarray(Image.fromarray(g.astype(np.uint8)).filter(
        ImageFilter.UnsharpMask(1.2, sharp, 2)), np.float32)
    x = np.clip(g / 255.0, 0, 1) ** gamma
    g = np.clip((x - 0.5) * contrast + 0.5, 0, 1) * 255.0
    if thresh:
        return np.where(g >= 128, 255, 0).astype(np.uint8)
    full = np.ones(g.shape, bool)
    return np.where(mi.atkinson(g, full), 255, 0).astype(np.uint8)


def _png(a):
    buf = io.BytesIO()
    Image.fromarray(a, "L").convert("1", dither=Image.NONE).save(buf, "PNG", optimize=True)
    return buf.getvalue()


def _frame(a, border=2, inner=1):
    h, w = a.shape
    a[:border, :], a[-border:, :], a[:, :border], a[:, -border:] = 0, 0, 0, 0
    o = border
    a[o:o + inner, o:w - o] = 255
    a[h - o - inner:h - o, o:w - o] = 255
    a[o:h - o, o:o + inner] = 255
    a[o:h - o, w - o - inner:w - o] = 255
    return a


def card(title):
    w, h = CARD
    m = 3
    iw = w - 2 * m
    bh = 36
    sh = h - 2 * m - bh
    scene = _grey(title, (iw, sh), SCENE_BOX, 0.85, 1.25, 120)
    banner = _grey(title, (iw, bh), BANNER_BOX, 1.0, 2.2, 150, thresh=True)
    a = np.full((h, w), 255, np.uint8)
    a[m:m + sh, m:m + iw] = scene
    a[m + sh:m + sh + bh, m:m + iw] = banner
    return _frame(a)


def icon(door_blob):
    rgb, mask = mi.load(door_blob)
    h, w = mask.shape
    size = (max(1, round(w * 26 / h)), 26)
    g = _grey(Image.fromarray(rgb), size, (0, 0, w, h), 0.8, 2.5, 150)
    mk = np.asarray(Image.fromarray(mask.astype(np.uint8) * 255).resize(size)) > 127
    a = np.full((32, 32), 255, np.uint8)
    ox = (32 - size[0]) // 2
    a[3:29, ox:ox + size[0]] = np.where(mk, g, 255)
    return _frame(a, 1, 0)


def launch_image(title):
    a = np.zeros((240, 400), np.uint8)
    t = _grey(title, (349, 240), (0, 0, 636, 437), 0.8, 1.1, 100)
    a[:, 25:25 + 349] = t
    return a


def build(title_blob, door_blob):
    im = Image.fromarray(mi.load(title_blob)[0])
    return {"launcher/card.png": _png(card(im)), "launcher/icon.png": _png(icon(door_blob)),
            "launcher/launchImage.png": _png(launch_image(im))}
