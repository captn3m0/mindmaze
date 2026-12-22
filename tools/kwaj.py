"""Decompress Microsoft KWAJ files (methods 0-3), as in libmspack's kwajd.c."""
import struct
import sys

MAGIC = b"KWAJ\x88\xf0\x27\xd1"


class _Bits:
    def __init__(self, data):
        self.data = data
        self.pos = 0
        self.limit = len(data) * 8

    def read(self, n):
        v = 0
        for _ in range(n):
            p = self.pos
            byte = self.data[p >> 3] if (p >> 3) < len(self.data) else 0
            v = (v << 1) | ((byte >> (7 - (p & 7))) & 1)
            self.pos = p + 1
        return v

    @property
    def over(self):
        return self.pos > self.limit


class _Huff:
    def __init__(self, lens):
        self.table = {}
        code = 0
        for length in range(1, 17):
            for sym, ln in enumerate(lens):
                if ln == length:
                    self.table[(length, code)] = sym
                    code += 1
            code <<= 1

    def read(self, bits):
        code = 0
        for length in range(1, 17):
            code = (code << 1) | bits.read(1)
            sym = self.table.get((length, code))
            if sym is not None:
                return sym
        raise ValueError("bad huffman code")


def _read_lens(bits, kind, n):
    if kind == 0:
        return [{16: 4, 32: 5, 64: 6, 256: 8}[n]] * n
    if kind == 3:
        return [bits.read(4) for _ in range(n)]
    c = bits.read(4)
    lens = [c]
    for _ in range(1, n):
        if kind == 1:
            if bits.read(1) == 0:
                pass
            elif bits.read(1) == 0:
                c += 1
            else:
                c = bits.read(4)
        else:
            sel = bits.read(2)
            c = bits.read(4) if sel == 3 else (c + sel - 1) & 0xFF
        lens.append(c)
    return lens


def _lzh(data):
    bits = _Bits(data)
    window = bytearray(b" " * 4096)
    out = bytearray()
    pos = 0
    types = [bits.read(4) for _ in range(6)]
    trees = [_Huff(_read_lens(bits, types[i], n)) for i, n in enumerate((16, 16, 32, 64, 256))]
    matchlen1, matchlen2, litlen, offsets, literal = trees
    lit_run = False
    while True:
        length = (matchlen2 if lit_run else matchlen1).read(bits)
        if bits.over:
            break
        if length > 0:
            length += 2
            lit_run = False
            offset = offsets.read(bits) << 6
            offset |= bits.read(6)
            if bits.over:
                break
            for _ in range(length):
                b = window[(pos + 4096 - offset) & 4095]
                window[pos] = b
                out.append(b)
                pos = (pos + 1) & 4095
        else:
            length = litlen.read(bits) + 1
            if bits.over:
                break
            lit_run = length != 32
            for _ in range(length):
                b = literal.read(bits)
                if bits.over:
                    return bytes(out)
                window[pos] = b
                out.append(b)
                pos = (pos + 1) & 4095
    return bytes(out)


def _szdd_lzss(data):
    window = bytearray(b" " * 4096)
    pos, out, i = 4096 - 16, bytearray(), 0
    while i < len(data):
        flags = data[i]
        i += 1
        for bit in range(8):
            if i >= len(data):
                break
            if flags & (1 << bit):
                window[pos] = data[i]
                out.append(data[i])
                pos = (pos + 1) & 4095
                i += 1
            else:
                if i + 1 >= len(data):
                    break
                mpos = data[i] | ((data[i + 1] & 0xF0) << 4)
                mlen = (data[i + 1] & 0x0F) + 3
                i += 2
                for _ in range(mlen):
                    b = window[mpos]
                    window[pos] = b
                    out.append(b)
                    pos, mpos = (pos + 1) & 4095, (mpos + 1) & 4095
    return bytes(out)


def unpack(blob):
    """Decompress a KWAJ stream; the .ITS discs store plain bitmaps."""
    return decompress(blob) if blob[:8] == MAGIC else blob


def decompress(blob):
    if blob[:8] != MAGIC:
        raise ValueError("not a KWAJ stream")
    method, data_off, flags = struct.unpack_from("<HHH", blob, 8)
    length = struct.unpack_from("<I", blob, 14)[0] if flags & 1 else None
    payload = blob[data_off:]
    if method == 0:
        out = payload
    elif method == 1:
        out = bytes(b ^ 0xFF for b in payload)
    elif method == 2:
        out = _szdd_lzss(payload)
    elif method == 3:
        out = _lzh(payload)
    else:
        raise ValueError(f"KWAJ method {method} not supported")
    return out[:length] if length is not None else out


if __name__ == "__main__":
    sys.stdout.buffer.write(decompress(open(sys.argv[1], "rb").read()))
