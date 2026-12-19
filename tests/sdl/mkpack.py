import struct, sys, os
from PIL import Image

src, out, wavdir = sys.argv[1:4]
os.makedirs(out + "/img", exist_ok=True)
os.makedirs(out + "/data", exist_ok=True)
if os.path.exists(src):
    im = Image.open(src).convert("RGB")
else:
    im = Image.new("RGB", (636, 437), (0, 255, 255))
    for y in range(437):
        for x in range(636):
            if (x - 318) ** 2 + (y - 218) ** 2 < 200 ** 2:
                im.putpixel((x, y), (x * 255 // 636, y * 255 // 437, 90))
w, h = im.size
px = im.load()
rows = bytearray()
for y in range(h - 1, -1, -1):
    for x in range(w):
        r, g, b = px[x, y]
        a = 0 if (r, g, b) == (0, 255, 255) else 255
        rows += bytes((b, g, r, a))
hdr = struct.pack("<2sIHHI", b"BM", 14 + 108 + len(rows), 0, 0, 14 + 108)
dib = struct.pack("<IiiHHIIiiII", 108, w, h, 1, 32, 3, len(rows), 2835, 2835, 0, 0)
dib += struct.pack("<IIII", 0xFF0000, 0xFF00, 0xFF, 0xFF000000) + b"BGRs" + bytes(36) + bytes(12)
dib = dib[:108]
open(out + "/img/TITLESCR.bmp", "wb").write(hdr + dib + rows)

names = ["S%d" % i for i in range(33)] + ["RIGHT", "WRONG"]
strs = ["x"] + names
g = b"MMZG" + struct.pack("<HHHHH", 1, 0, 636, 301, len(strs))
for s in strs:
    g += struct.pack("<H", len(s)) + s.encode()
g += struct.pack("<H", 1) + bytes(26)
g += struct.pack("<H", 1) + bytes(4)
g += struct.pack("<H", 1) + bytes(12)
g += struct.pack("<HH", 7, 1) + struct.pack("<H", 2) + struct.pack("<HH", 0, 0)
g += struct.pack("<H", 1) + struct.pack("<HH", 1, 0)
g += struct.pack("<H", 1) + struct.pack("<H", 0)
g += struct.pack("<H", 1) + struct.pack("<H", 0)
g += struct.pack("<H", 1) + struct.pack("<H", 0)
g += struct.pack("<H", len(names)) + b"".join(struct.pack("<H", i + 1) for i in range(len(names)))
open(out + "/data/game.bin", "wb").write(g)
