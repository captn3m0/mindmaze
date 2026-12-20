"""Turn Playdate PBM captures (see src/playdate/pd_autorun.c) into 2x PNGs in LCD colours."""
import sys
from pathlib import Path

from PIL import Image

INK, PAPER = (49, 47, 40), (177, 174, 167)
src, out = Path(sys.argv[1]), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
for f in sorted(src.glob("*.pbm")):
    im = Image.open(f).convert("1").resize((800, 480), Image.NEAREST)
    pal = Image.frombytes("P", im.size, bytes(0 if v == 0 else 1 for v in im.convert("L").tobytes()))
    pal.putpalette(list(INK) + list(PAPER) + [0] * 750)
    pal.save(out / f"playdate-{f.stem}.png", optimize=True)
    print(f.stem)
