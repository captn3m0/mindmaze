"""Tiny PE reader: map virtual addresses to file bytes."""
import struct


class PE:
    def __init__(self, path):
        self._init(open(path, "rb").read())

    @classmethod
    def from_bytes(cls, data):
        o = cls.__new__(cls)
        o._init(data)
        return o

    def _init(self, data):
        self.d = data
        e = struct.unpack_from("<I", self.d, 0x3C)[0]
        nsec = struct.unpack_from("<H", self.d, e + 6)[0]
        opt = struct.unpack_from("<H", self.d, e + 20)[0]
        self.base = struct.unpack_from("<I", self.d, e + 24 + 28)[0]
        self.secs = []
        s = e + 24 + opt
        for i in range(nsec):
            name, vsize, va, rsize, raw = struct.unpack_from("<8sIIII", self.d, s + 40 * i)
            self.secs.append((name.rstrip(b"\0").decode(), self.base + va, vsize, raw, rsize))

    def off(self, va):
        for _n, sva, vs, raw, rs in self.secs:
            if sva <= va < sva + max(vs, rs):
                return raw + va - sva if va - sva < rs else None
        return None

    def u32(self, va):
        o = self.off(va)
        return 0 if o is None else struct.unpack_from("<I", self.d, o)[0]

    def i16(self, va):
        o = self.off(va)
        return 0 if o is None else struct.unpack_from("<h", self.d, o)[0]

    def cstr(self, va):
        o = self.off(va)
        if o is None:
            return None
        e = self.d.index(b"\0", o)
        return self.d[o:e].decode("latin-1")
