# Throwaway mono asset pack for exercising the Playdate backend without tools/build_assets.py
import os, shutil, struct, subprocess, sys
from PIL import Image

out = sys.argv[1]
src_png = os.environ.get("PD_TEST_PNG", "build/pack/color/img/TITLESCR.bmp")
bag = os.environ.get("PD_TEST_BAG", "build/pack/color/snd")
for d in ("img", "snd", "mus", "mid", "data"):
    os.makedirs(os.path.join(out, d), exist_ok=True)


def atkinson(grey, w, h, opaque):
    px = [float(v) for v in grey.getdata()]
    res = [255] * (w * h)
    for y in range(h):
        for x in range(w):
            i = y * w + x
            if not opaque[i]:
                continue
            old = px[i]
            new = 255 if old >= 128 else 0
            res[i] = new
            err = (old - new) / 8.0
            for dx, dy in ((1, 0), (2, 0), (-1, 1), (0, 1), (1, 1), (0, 2)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and ny < h and opaque[ny * w + nx]:
                    px[ny * w + nx] += err
    return res


def make_image():
    if os.path.exists(src_png):
        im = Image.open(src_png).convert("RGB")
    else:
        im = Image.new("RGB", (437, 480), (0, 255, 255))
        for y in range(480):
            for x in range(437):
                if (x - 218) ** 2 + (y - 240) ** 2 < 200 ** 2:
                    im.putpixel((x, y), (x * 255 // 437, y * 255 // 480, 90))
    w, h = round(im.width * 240 / 437), round(im.height * 240 / 437)
    mask = Image.new("L", im.size, 255)
    mask.putdata([0 if p == (0, 255, 255) else 255 for p in im.getdata()])
    grey = im.resize((w, h), Image.LANCZOS).convert("L").point(lambda v: min(255, int(v * 1.1)))
    alpha = mask.resize((w, h), Image.LANCZOS).point(lambda v: 255 if v >= 128 else 0)
    opaque = [v > 0 for v in alpha.getdata()]
    bits = atkinson(grey, w, h, opaque)
    pal = Image.new("P", (w, h))
    pal.putpalette([0, 0, 0, 255, 255, 255, 0, 0, 0])
    pal.putdata([2 if not o else (1 if b else 0) for o, b in zip(opaque, bits)])
    pal.save(os.path.join(out, "img", "TITLESCR.png"), transparency=2, bits=2)


def wav(dst, args):
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error"] + args + ["-c:a", "adpcm_ima_wav", "-ar", "22050", "-ac", "1", dst], check=True)


def make_audio():
    for name in ("RIGHT", "WRONG"):
        s = os.path.join(bag, name + ".wav")
        a = ["-i", s] if os.path.exists(s) else ["-f", "lavfi", "-i", "sine=frequency=%d:duration=0.5" % (880 if name == "RIGHT" else 220)]
        wav(os.path.join(out, "snd", name + ".wav"), a)
    wav(os.path.join(out, "mus", "INTRO.wav"), ["-f", "lavfi", "-i", "sine=frequency=330:duration=3"])
    ev = b""
    for n in (60, 64, 67, 72):
        ev += b"\x00\x90" + bytes([n, 90]) + b"\x83\x60\x80" + bytes([n, 0])
    ev += b"\x00\xff\x2f\x00"
    trk = b"MTrk" + struct.pack(">I", len(ev)) + ev
    open(os.path.join(out, "mid", "QUESTION.mid"), "wb").write(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + trk)


def make_game_bin():
    names = ["SND%02d" % i for i in range(33)] + ["RIGHT", "WRONG"]
    strs = ["DOOR", "ALL"] + names
    b = b"MMZG" + struct.pack("<HHHH", 1, 1, 636, 301) + struct.pack("<H", len(strs))
    for s in strs:
        b += struct.pack("<H", len(s)) + s.encode()
    b += struct.pack("<H", 2) + b"".join(struct.pack("<Hhhhhhh", 0, 1, 2, 3, 4, 5, 6) + bytes(8) + struct.pack("<HH", 0, 0) for _ in range(2))
    b += struct.pack("<H", 6) + b"".join(struct.pack("<HH", 0, 1) for _ in range(6))
    b += struct.pack("<H", 6) + b"".join(struct.pack("<HHII", 1, 1, 0, 9) for _ in range(6))
    b += struct.pack("<HH", 7, 23) + b"".join(struct.pack("<HH", 1, 1) for _ in range(23))
    b += struct.pack("<H", 1) + struct.pack("<HH", 0x7149, 1)
    b += struct.pack("<H", 9) + struct.pack("<H", 1) * 9
    b += struct.pack("<H", 1) + struct.pack("<H", 1)
    b += struct.pack("<H", 1) + struct.pack("<H", 1)
    b += struct.pack("<H", 35) + b"".join(struct.pack("<H", 2 + i) for i in range(35))
    open(os.path.join(out, "data", "game.bin"), "wb").write(b)


make_image()
make_audio()
make_game_bin()
