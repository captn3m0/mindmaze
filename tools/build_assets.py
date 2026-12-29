#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow", "numpy", "kaitaistruct>=0.11"]
# ///
"""Convert the user's Encarta CD or DVD (96, 2002, 2004, 2005) into a MindMaze asset pack (see docs/FORMATS.md)."""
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
import mmz_banks  # noqa: E402
import mmz_game as game  # noqa: E402
import mmz_img as img  # noqa: E402
import mmz_fonts  # noqa: E402
import mmz_launcher  # noqa: E402
import mmz_ocr  # noqa: E402
import mmz_questions as questions  # noqa: E402
import mmz_theme93  # noqa: E402
from releases import RELEASES, open_bag  # noqa: E402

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

    def exists(self, rel):
        return self._find(rel) is not None


class IsoSource:
    def __init__(self, path):
        self.fs = isofs.IsoFS(path)

    def read(self, rel):
        return self.fs.read(rel)

    def exists(self, rel):
        return self.fs.exists(rel)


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
    ap.add_argument("--banks", help="folder of <year>/MINDMAZE.DB and .IDX from other editions")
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

    release = next((r for r in RELEASES if cd.exists(r.exe) and cd.exists(r.bag)), None)
    if release is None:
        die("no supported MindMaze release on this disc (see docs/FORMATS.md)")
    files = {}
    for rel, want in release.sources.items():
        try:
            files[rel] = cd.read(rel)
        except FileNotFoundError:
            die(f"missing {rel} on the CD")
        got = hashlib.sha1(files[rel]).hexdigest()
        if got != want:
            die(f"{rel}: SHA-1 mismatch, expected {want} got {got}")
    print(f"found Encarta {release.name}", file=sys.stderr)

    out = a.out
    scale = img.scale_for("", mono)
    if release.midi_in_bag:
        au.need("7z")
    bag = open_bag(release, files[release.bag])
    pages = mmz_ocr.build(bag, a.verbose)
    exe = files[release.exe]
    write(out, "data/items.csv", game.build_items(exe, scale, release))
    for rel, data in game.build_texts(exe, release, files.get(release.strings), pages).items():
        write(out, rel, data)
    mono = 2 if web else int(mono)
    year = questions.year(release.name)
    rows = questions.read(files[release.db], files[release.idx], year)
    csv_bytes = mmz_banks.build(a.banks, year, rows) if a.banks else questions.write_csv(rows)
    write(out, "data/questions.csv", csv_bytes)
    if a.target != "mono":
        ext, data = img.app_icon(exe, web)
        write(out, f"img/ENCARTA.{ext}", data)
    theme = mmz_theme93.build(a.banks, web) if a.banks and a.target != "mono" else {}
    for rel, data in theme.items():
        write(out, rel, data)

    names = [n for n in bag.files if not n.startswith("|")]
    imgs = [(n[:-4], bag.read(n), mono) for n in names if n.upper().endswith(".DI$")]
    snds = [(n[:-4], bag.read(n), mono) for n in names if n.upper().endswith(".WAV")]
    mids = []
    for n in au.MUSIC:
        if release.midi_in_bag:
            m = bag.files.get(f"{n}.MID")
        else:
            path = f"ENCYC96/MM/MIDI/{n}.MID"
            m = cd.read(path) if cd.exists(path) else None
        if m is None:
            if not release.midi_in_bag:
                die(f"missing MIDI {n}.MID on the CD")
            print(f"note: Encarta {release.name} has no {n}.MID, left out", file=sys.stderr)
            continue
        mids.append((n, au.filter_midi(m)))
    if theme:
        mids += [(n, au.filter_midi(m)) for n, m in mmz_theme93.midis(a.banks)]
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


if __name__ == "__main__":
    main()
