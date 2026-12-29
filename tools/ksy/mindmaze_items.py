# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class MindmazeItems(KaitaiStruct):
    """A run of records, one per door, wall, person or piece of furniture. The
    table is in the data section of the program; the pointers at `groups` in
    tools/releases.py lead to its parts. Coordinates are in a 636x301 view.
    """
    def __init__(self, _io, _parent=None, _root=None):
        super(MindmazeItems, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self._read()

    def _read(self):
        self.items = []
        i = 0
        while not self._io.is_eof():
            self.items.append(MindmazeItems.Item(self._io, self, self._root))
            i += 1



    def _fetch_instances(self):
        pass
        for i in range(len(self.items)):
            pass
            self.items[i]._fetch_instances()


    class Item(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(MindmazeItems.Item, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.ptr_name = self._io.read_u4le()
            self.x = self._io.read_s4le()
            self.y = self._io.read_s4le()
            self.reserved1 = self._io.read_bytes(8)
            self.left = self._io.read_s4le()
            self.top = self._io.read_s4le()
            self.right = self._io.read_s4le()
            self.bottom = self._io.read_s4le()
            self.unknown = self._io.read_u4le()
            self.zones = []
            for i in range(7):
                self.zones.append(self._io.read_u1())

            self.padding = self._io.read_bytes(1)
            self.flags = self._io.read_u2le()
            self.click = self._io.read_u2le()
            self.reserved2 = self._io.read_bytes(4)


        def _fetch_instances(self):
            pass
            for i in range(len(self.zones)):
                pass




