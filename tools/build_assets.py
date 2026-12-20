#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow", "numpy"]
# ///
"""Convert the user's Encarta 96 CD into a MindMaze asset pack (see docs/FORMATS.md)."""
import argparse
import hashlib
import multiprocessing
import os
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import isofs  # noqa: E402
import kwaj  # noqa: E402,F401
import mmz_audio as au  # noqa: E402
import mmz_game as game  # noqa: E402
import mmz_img as img  # noqa: E402
import mmz_fonts  # noqa: E402
import mmz_launcher  # noqa: E402
import mmz_ocr  # noqa: E402
from mvfs import MVFS  # noqa: E402

SOURCES = {
    "ENCARTA/ENC9632.EXE": "5e99d968914582bb5a15948ab3ff7e216ae3dcec",
    "ENCYC96/MINDMAZE.DB": "1975ad809342b5a3fe3e03df7012997103f1c464",
    "ENCYC96/MINDMAZE.IDX": "81627eb187355d1ebb9bff56b75dab1e4872f3ba",
    "ENCYC96/MMBAG.M14": "9984404582ca7016df0c8e94c755442e01ba6c06",
}


class DirSource:
    def __init__(self, root):
        self.root = root

    def _find(self, rel):
        cur = self.root
        for part in [p for p in rel.split("/") if p]:
            try:
                names = os.listdir(cur)
            except OSError:
                return None
            hit = next((n for n in names if n.upper() == part.upper()), None)
            if hit is None:
                return None
            cur = os.path.join(cur, hit)
        return cur

    def read(self, rel):
        p = self._find(rel)
        if p is None:
            raise FileNotFoundError(rel)
        return open(p, "rb").read()

    def midi(self, name):
        for d in ("ENCYC96/MM/MIDI", "MIDI", "ENCYC96/MIDI"):
            p = self._find(f"{d}/{name}.MID")
            if p:
                return open(p, "rb").read()
        return None


class IsoSource:
    def __init__(self, path):
        self.fs = isofs.IsoFS(path)

    def read(self, rel):
        return self.fs.read(rel)

    def midi(self, name):
        p = f"ENCYC96/MM/MIDI/{name}.MID"
        return self.fs.read(p) if self.fs.exists(p) else None


def die(msg):
    sys.exit(f"error: {msg}")


def write(out, rel, data):
    path = os.path.join(out, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def _img_job(args):
    name, blob, mono = args
    ext, data, size = img.convert(name, blob, mono == 1, mono == 2)
    return name, ext, data


def _snd_job(args):
    name, wav, mono = args
    return name, au.encode_sound(wav, mono != 0)


def _mus_job(args):
    name, mid, sf, mono = args
    data, secs = au.render_music(mid, sf, mono == 1, mono == 2)
    return name, data, secs


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--target", choices=("color", "mono", "web"), required=True)
    ap.add_argument("--out", required=True)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--iso")
    src.add_argument("--cd")
    ap.add_argument("--soundfont")
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    a = ap.parse_args()
    mono = a.target == "mono"
    web = a.target == "web"

    au.need("ffmpeg")
    if a.soundfont:
        au.need("fluidsynth")
        if not os.path.isfile(a.soundfont):
            die(f"soundfont not found: {a.soundfont}")
    for label, path in (("ISO", a.iso), ("CD directory", a.cd)):
        if path and not os.path.exists(path):
            die(f"{label} not found: {path}")
    try:
        cd = IsoSource(a.iso) if a.iso else DirSource(a.cd)
    except ValueError as e:
        die(str(e))

    files = {}
    for rel, want in SOURCES.items():
        try:
            files[rel] = cd.read(rel)
        except FileNotFoundError:
            die(f"missing {rel} on the CD")
        got = hashlib.sha1(files[rel]).hexdigest()
        if got != want:
            die(f"{rel}: SHA-1 mismatch, expected {want} got {got}")

    out = a.out
    scale = img.scale_for("", mono)
    bag = MVFS_from(files["ENCYC96/MMBAG.M14"])
    pages = mmz_ocr.build(bag, a.verbose)
    exe = files["ENCARTA/ENC9632.EXE"]
    write(out, "data/game.bin", game.build_game(exe, mono, scale))
    for rel, data in game.build_texts(exe, pages).items():
        write(out, rel, data)
    mono = 2 if web else int(mono)
    cats = game.category_names(exe)
    write(out, "data/questions.csv",
          game.build_questions(files["ENCYC96/MINDMAZE.DB"], files["ENCYC96/MINDMAZE.IDX"], cats))

    names = [n for n in bag.files if not n.startswith("|")]
    imgs = [(n[:-4], bag.read(n), mono) for n in names if n.upper().endswith(".DI$")]
    snds = [(n[:-4], bag.read(n), mono) for n in names if n.upper().endswith(".WAV")]
    mids = []
    for n in au.MUSIC:
        m = cd.midi(n)
        if m is None:
            die(f"missing MIDI {n}.MID on the CD")
        mids.append((n, au.filter_midi(m)))
    if a.target == "mono":
        for rel, data in mmz_launcher.build(bag.read("TITLESCR.DI$"), bag.read("NDOOR.DI$")).items():
            write(out, rel, data)
    for n, m in mids:
        if not web:
            write(out, f"mid/{n}.mid", m)
    if a.target != "mono":
        fdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts")
        for fn in sorted(os.listdir(fdir)) if os.path.isdir(fdir) else ():
            with open(os.path.join(fdir, fn), "rb") as f:
                write(out, f"fonts/{fn}", f.read())
    else:
        ttf = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "UnifrakturMaguntia-Book.ttf")
        if os.path.exists(ttf):
            for rel, data in mmz_fonts.build(ttf)[0].items():
                write(out, rel, data)
        else:
            print("warning: fonts/UnifrakturMaguntia-Book.ttf missing, no Fraktur fonts", file=sys.stderr)

    with ProcessPoolExecutor(a.jobs, mp_context=_ctx()) as ex:
        for name, ext, data in ex.map(_img_job, imgs, chunksize=2):
            write(out, f"img/{name}.{ext}", data)
        for name, data in ex.map(_snd_job, snds):
            write(out, f"snd/{name}.wav", data)
        if a.soundfont:
            jobs = [(n, m, a.soundfont, mono) for n, m in mids]
            for name, data, secs in ex.map(_mus_job, jobs):
                write(out, f"mus/{name}.wav", data)
                print(f"music {name}: {secs:.3f}s", file=sys.stderr)
    print(f"wrote {a.target} pack: {len(imgs)} images, {len(snds)} sounds, "
          f"{len(mids)} midi to {out}")


def _ctx():
    ms = multiprocessing.get_all_start_methods()
    return multiprocessing.get_context("fork" if "fork" in ms else None)


def MVFS_from(data):
    import tempfile
    with tempfile.NamedTemporaryFile() as f:
        f.write(data)
        f.flush()
        return MVFS(f.name)


if __name__ == "__main__":
    main()
