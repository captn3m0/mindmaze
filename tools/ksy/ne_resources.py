# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class NeResources(KaitaiStruct):
    """Only what leads to the resources, such as the 1993 MindMaze bitmaps in
    GAMEUTIL.DLL. Resource and type names are not read.
    """
    def __init__(self, _io, _parent=None, _root=None):
        super(NeResources, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self._read()

    def _read(self):
        pass


    def _fetch_instances(self):
        pass
        _ = self.ne_magic
        if hasattr(self, '_m_ne_magic'):
            pass

        _ = self.ofs_ne
        if hasattr(self, '_m_ofs_ne'):
            pass

        _ = self.ofs_resource_table
        if hasattr(self, '_m_ofs_resource_table'):
            pass

        _ = self.resource_table
        if hasattr(self, '_m_resource_table'):
            pass
            self._m_resource_table._fetch_instances()


    class Group(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(NeResources.Group, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.type_id = self._io.read_u2le()
            if self.type_id != 0:
                pass
                self.num_resources = self._io.read_u2le()

            if self.type_id != 0:
                pass
                self.reserved = self._io.read_u4le()

            if self.type_id != 0:
                pass
                self.resources = []
                for i in range(self.num_resources):
                    self.resources.append(NeResources.Resource(self._io, self, self._root))




        def _fetch_instances(self):
            pass
            if self.type_id != 0:
                pass

            if self.type_id != 0:
                pass

            if self.type_id != 0:
                pass
                for i in range(len(self.resources)):
                    pass
                    self.resources[i]._fetch_instances()




    class Resource(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(NeResources.Resource, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.ofs_shifted = self._io.read_u2le()
            self.len_shifted = self._io.read_u2le()
            self.flags = self._io.read_u2le()
            self.id = self._io.read_u2le()
            self.reserved = self._io.read_u4le()


        def _fetch_instances(self):
            pass
            _ = self.data
            if hasattr(self, '_m_data'):
                pass


        @property
        def data(self):
            if hasattr(self, '_m_data'):
                return self._m_data

            io = self._root._io
            _pos = io.pos()
            io.seek(self.ofs_shifted << self._root.resource_table.align_shift)
            self._m_data = io.read_bytes(self.len_shifted << self._root.resource_table.align_shift)
            io.seek(_pos)
            return getattr(self, '_m_data', None)


    class ResourceTable(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(NeResources.ResourceTable, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.align_shift = self._io.read_u2le()
            self.groups = []
            i = 0
            while True:
                _ = NeResources.Group(self._io, self, self._root)
                self.groups.append(_)
                if _.type_id == 0:
                    break
                i += 1


        def _fetch_instances(self):
            pass
            for i in range(len(self.groups)):
                pass
                self.groups[i]._fetch_instances()



    @property
    def ne_magic(self):
        if hasattr(self, '_m_ne_magic'):
            return self._m_ne_magic

        _pos = self._io.pos()
        self._io.seek(self.ofs_ne)
        self._m_ne_magic = self._io.read_bytes(2)
        if not self._m_ne_magic == b"\x4E\x45":
            raise kaitaistruct.ValidationNotEqualError(b"\x4E\x45", self._m_ne_magic, self._io, u"/instances/ne_magic")
        self._io.seek(_pos)
        return getattr(self, '_m_ne_magic', None)

    @property
    def ofs_ne(self):
        if hasattr(self, '_m_ofs_ne'):
            return self._m_ofs_ne

        _pos = self._io.pos()
        self._io.seek(60)
        self._m_ofs_ne = self._io.read_u4le()
        self._io.seek(_pos)
        return getattr(self, '_m_ofs_ne', None)

    @property
    def ofs_resource_table(self):
        """Relative to the NE header."""
        if hasattr(self, '_m_ofs_resource_table'):
            return self._m_ofs_resource_table

        _pos = self._io.pos()
        self._io.seek(self.ofs_ne + 36)
        self._m_ofs_resource_table = self._io.read_u2le()
        self._io.seek(_pos)
        return getattr(self, '_m_ofs_resource_table', None)

    @property
    def resource_table(self):
        if hasattr(self, '_m_resource_table'):
            return self._m_resource_table

        _pos = self._io.pos()
        self._io.seek(self.ofs_ne + self.ofs_resource_table)
        self._m_resource_table = NeResources.ResourceTable(self._io, self, self._root)
        self._io.seek(_pos)
        return getattr(self, '_m_resource_table', None)


