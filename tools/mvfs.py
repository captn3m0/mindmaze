"""Read the internal file system of a Multimedia Viewer (.M14) or WinHelp file."""
import struct
import sys


class MVFS:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        magic, dirstart, _free, _size = struct.unpack_from("<IiiI", self.data, 0)
        if magic != 0x00035F3F:
            raise ValueError("not a Multimedia Viewer/WinHelp file")
        self.files = self._read_dir(dirstart)

    def _read_dir(self, off):
        d = self.data
        bt = off + 9
        magic, _flags, pagesize = struct.unpack_from("<HHH", d, bt)
        if magic != 0x293B:
            raise ValueError("bad directory b-tree")
        root, _neg1, total, levels, _entries = struct.unpack_from("<hhhhi", d, bt + 26)
        pages = bt + 38
        page = root
        for _ in range(levels - 1):
            page = struct.unpack_from("<h", d, pages + page * pagesize + 4)[0]
        out = {}
        while page != -1:
            p = pages + page * pagesize
            _unused, n, _prev, nxt = struct.unpack_from("<hhhh", d, p)
            q = p + 8
            for _ in range(n):
                e = d.index(b"\0", q)
                name = d[q:e].decode("latin-1")
                out[name] = struct.unpack_from("<i", d, e + 1)[0]
                q = e + 5
            page = nxt
        return out

    def read(self, name):
        off = self.files[name]
        _res, used, _fl = struct.unpack_from("<iiB", self.data, off)
        return self.data[off + 9:off + 9 + used]


if __name__ == "__main__":
    fs = MVFS(sys.argv[1])
    for name, off in sorted(fs.files.items(), key=lambda x: x[1]):
        print(f"{off:9d} {len(fs.read(name)):8d} {name}")
