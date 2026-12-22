"""Minimal ISO 9660 and High Sierra reader with case-insensitive path lookup."""
import struct

SECTOR = 2048


class IsoFS:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.f.seek(16 * SECTOR)
        pvd = self.f.read(SECTOR)
        # High Sierra (Encarta 93 and 94) shifts the descriptor and the flags byte
        hs = pvd[9:14] == b"CDROM"
        if pvd[1:6] != b"CD001" and not hs:
            raise ValueError(f"{path}: not an ISO 9660 image")
        self.flags = 24 if hs else 25
        self.root = self._record(pvd, 180 if hs else 156)
        self.cache = {}

    def _record(self, buf, o):
        lba, size = struct.unpack_from("<I4xI", buf, o + 2)[0], struct.unpack_from("<I", buf, o + 10)[0]
        return {"lba": lba, "size": size, "dir": bool(buf[o + self.flags] & 2)}

    def _list(self, node):
        key = node["lba"]
        if key in self.cache:
            return self.cache[key]
        self.f.seek(node["lba"] * SECTOR)
        buf = self.f.read(node["size"])
        out, o = {}, 0
        while o < len(buf):
            n = buf[o]
            if n == 0:
                o = (o // SECTOR + 1) * SECTOR
                continue
            nlen = buf[o + 32]
            name = buf[o + 33:o + 33 + nlen]
            if name not in (b"\0", b"\1"):
                s = name.decode("latin-1").split(";")[0].rstrip(".").upper()
                out[s] = self._record(buf, o)
            o += n
        self.cache[key] = out
        return out

    def find(self, path):
        node = self.root
        for part in [p for p in path.replace("\\", "/").split("/") if p]:
            node = self._list(node).get(part.upper())
            if node is None:
                return None
        return node

    def exists(self, path):
        return self.find(path) is not None

    def listdir(self, path):
        node = self.find(path)
        return sorted(self._list(node)) if node else []

    def read(self, path):
        node = self.find(path)
        if node is None or node["dir"]:
            raise FileNotFoundError(path)
        self.f.seek(node["lba"] * SECTOR)
        return self.f.read(node["size"])
