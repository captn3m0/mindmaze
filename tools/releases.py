"""Per-release file names, checksums and table addresses of the supported discs."""
import os
import subprocess
import tempfile
from dataclasses import dataclass

from mvfs import MVFS


@dataclass(frozen=True)
class Release:
    name: str
    exe: str
    bag: str
    db: str
    idx: str
    sources: dict
    items: int
    groups: int
    speech: int
    counts: int
    messages: tuple
    strings: str = ""
    midi_in_bag: bool = False


def _modern(name, exe, dll, bag, hashes, **tables):
    files = [f"EE/ENCARTA/{f}" for f in (exe, dll, bag, "MINDMAZE.DB", "MINDMAZE.IDX")]
    return Release(name, files[0], files[2], files[3], files[4], dict(zip(files, hashes)),
                   strings=files[1], midi_in_bag=True, **tables)


RELEASES = (
    Release("96", "ENCARTA/ENC9632.EXE", "ENCYC96/MMBAG.M14", "ENCYC96/MINDMAZE.DB", "ENCYC96/MINDMAZE.IDX", {
        "ENCARTA/ENC9632.EXE": "5e99d968914582bb5a15948ab3ff7e216ae3dcec",
        "ENCYC96/MINDMAZE.DB": "1975ad809342b5a3fe3e03df7012997103f1c464",
        "ENCYC96/MINDMAZE.IDX": "81627eb187355d1ebb9bff56b75dab1e4872f3ba",
        "ENCYC96/MMBAG.M14": "9984404582ca7016df0c8e94c755442e01ba6c06",
    }, 0x51D600, 0x51E5C0, 0x529204, 0x529264, (0x51D2B8, 0x51EFA0, 0x51EF80)),
    _modern("2002", "ENC2002.EXE", "ENCR2002.DLL", "MINDMAZE.ITS", (
        "4d94dd67fb8395414091c6ec002ebe8d5a9767a2", "7486378b079fc224a0a1b68b9927b046ea2f37f7",
        "8d906599ec5cdd846c86ef73234e0df64ef3fe01", "7907b9d3b00c8814be7bf9033c0c1648f49633a2",
        "7ced2a744df9298818ffaed6ce7a9d8c22754968"),
        items=0x611428, groups=0x612378, speech=0x6135AC, counts=0x613608,
        messages=(0x610FD4, 0x612880, 0x612860)),
    _modern("2004", "ENCARTA.EXE", "ENCARTAR.DLL", "MINDMAZE.ITS", (
        "486d74f6d3bd69dc0051cfb05c00fe06160e503d", "1ec4a4df63ad5271ce71113bbe570e90cfc397f1",
        "188cd9498965930300fa73f147f3bdd5e8874509", "de30df1fea70d41c6b9c7574545211d5cb419b8e",
        "56a6dd7077cf9ea776c7992c64fa5bec9271c684"),
        items=0x6A5C58, groups=0x6A6BA8, speech=0x6A6F6C, counts=0x6A6FCC,
        messages=(0x63953C, 0x63AB48, 0x63AB24)),
    _modern("2005", "ENCARTA.EXE", "ENCARTAR.DLL", "MINDMAZE.EIT", (
        "60ffe1696e3a7d658299f9d6904c4372113012d4", "3fff74d33ff68973d9d349486375996267b8a4cc",
        "188cd9498965930300fa73f147f3bdd5e8874509", "d46156594c7c5cf5da42661eb5a87a54bd2a8d0c",
        "f4a37f5c1c96c5ce67bccb661794416e03ce03d6"),
        items=0x6B8F78, groups=0x6B9EC8, speech=0x6BA28C, counts=0x6BA2EC,
        messages=(0x64ADC4, 0x64C3D0, 0x64C3AC)),
)


class ItsBag:
    """MINDMAZE.ITS/.EIT, unpacked with 7z and named like the entries of MMBAG.M14."""

    def __init__(self, data):
        self.files = {}
        with tempfile.TemporaryDirectory() as td:
            src = os.path.join(td, "bag.its")
            with open(src, "wb") as f:
                f.write(data)
            out = os.path.join(td, "out")
            subprocess.run(["7z", "x", "-y", f"-o{out}", src], check=True, capture_output=True)
            base = os.path.join(out, "baggage")
            for n in sorted(os.listdir(base)):
                key = n.upper()
                key = key[:-4] + ".DI$" if key.endswith(".DIB") else key
                with open(os.path.join(base, n), "rb") as f:
                    self.files[key] = f.read()

    def read(self, name):
        return self.files[name]


def open_bag(release, data):
    if release.midi_in_bag:
        return ItsBag(data)
    with tempfile.NamedTemporaryFile() as f:
        f.write(data)
        f.flush()
        return MVFS(f.name)
