# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class ViewerFilesystem(KaitaiStruct):
    """Files listed by name in a B+ tree directory. To list them, start at
    `root_page`, take `index.first_child` for each level but the last, then
    follow `leaf.next_page` until it is -1.
    """
    def __init__(self, _io, _parent=None, _root=None):
        super(ViewerFilesystem, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self._read()

    def _read(self):
        self.magic = self._io.read_bytes(4)
        if not self.magic == b"\x3F\x5F\x03\x00":
            raise kaitaistruct.ValidationNotEqualError(b"\x3F\x5F\x03\x00", self.magic, self._io, u"/seq/0")
        self.ofs_directory = self._io.read_s4le()
        self.ofs_free_list = self._io.read_s4le()
        self.len_filesystem = self._io.read_u4le()


    def _fetch_instances(self):
        pass
        _ = self.directory
        if hasattr(self, '_m_directory'):
            pass
            self._m_directory._fetch_instances()


    class Directory(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.Directory, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.header = ViewerFilesystem.FileHeader(self._io, self, self._root)
            self.magic = self._io.read_bytes(2)
            if not self.magic == b"\x3B\x29":
                raise kaitaistruct.ValidationNotEqualError(b"\x3B\x29", self.magic, self._io, u"/types/directory/seq/1")
            self.flags = self._io.read_u2le()
            self.len_page = self._io.read_u2le()
            self.key_format = self._io.read_bytes(16)
            self.unknown = self._io.read_bytes(4)
            self.root_page = self._io.read_s2le()
            self.reserved = self._io.read_s2le()
            self.num_pages = self._io.read_s2le()
            self.num_levels = self._io.read_s2le()
            self.num_files = self._io.read_s4le()
            self._raw_pages = []
            self.pages = []
            for i in range(self.num_pages):
                self._raw_pages.append(self._io.read_bytes(self.len_page))
                _io__raw_pages = KaitaiStream(BytesIO(self._raw_pages[i]))
                self.pages.append(ViewerFilesystem.Page(_io__raw_pages, self, self._root))



        def _fetch_instances(self):
            pass
            self.header._fetch_instances()
            for i in range(len(self.pages)):
                pass
                self.pages[i]._fetch_instances()



    class Entry(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.Entry, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.name = (self._io.read_bytes_term(0, False, True, True)).decode(u"windows-1252")
            self.ofs_file = self._io.read_s4le()


        def _fetch_instances(self):
            pass
            _ = self.file
            if hasattr(self, '_m_file'):
                pass
                self._m_file._fetch_instances()


        @property
        def file(self):
            if hasattr(self, '_m_file'):
                return self._m_file

            io = self._root._io
            _pos = io.pos()
            io.seek(self.ofs_file)
            self._m_file = ViewerFilesystem.File(io, self, self._root)
            io.seek(_pos)
            return getattr(self, '_m_file', None)


    class File(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.File, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.header = ViewerFilesystem.FileHeader(self._io, self, self._root)
            self.contents = self._io.read_bytes(self.header.len_contents)


        def _fetch_instances(self):
            pass
            self.header._fetch_instances()


    class FileHeader(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.FileHeader, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.len_reserved = self._io.read_s4le()
            self.len_contents = self._io.read_s4le()
            self.flags = self._io.read_u1()


        def _fetch_instances(self):
            pass


    class IndexPage(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.IndexPage, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.unused = self._io.read_s2le()
            self.num_entries = self._io.read_s2le()
            self.first_child = self._io.read_s2le()


        def _fetch_instances(self):
            pass


    class LeafPage(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.LeafPage, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.unused = self._io.read_s2le()
            self.num_entries = self._io.read_s2le()
            self.prev_page = self._io.read_s2le()
            self.next_page = self._io.read_s2le()
            self.entries = []
            for i in range(self.num_entries):
                self.entries.append(ViewerFilesystem.Entry(self._io, self, self._root))



        def _fetch_instances(self):
            pass
            for i in range(len(self.entries)):
                pass
                self.entries[i]._fetch_instances()



    class Page(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(ViewerFilesystem.Page, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            pass


        def _fetch_instances(self):
            pass
            _ = self.index
            if hasattr(self, '_m_index'):
                pass
                self._m_index._fetch_instances()

            _ = self.leaf
            if hasattr(self, '_m_leaf'):
                pass
                self._m_leaf._fetch_instances()


        @property
        def index(self):
            if hasattr(self, '_m_index'):
                return self._m_index

            _pos = self._io.pos()
            self._io.seek(0)
            self._m_index = ViewerFilesystem.IndexPage(self._io, self, self._root)
            self._io.seek(_pos)
            return getattr(self, '_m_index', None)

        @property
        def leaf(self):
            if hasattr(self, '_m_leaf'):
                return self._m_leaf

            _pos = self._io.pos()
            self._io.seek(0)
            self._m_leaf = ViewerFilesystem.LeafPage(self._io, self, self._root)
            self._io.seek(_pos)
            return getattr(self, '_m_leaf', None)


    @property
    def directory(self):
        if hasattr(self, '_m_directory'):
            return self._m_directory

        _pos = self._io.pos()
        self._io.seek(self.ofs_directory)
        self._m_directory = ViewerFilesystem.Directory(self._io, self, self._root)
        self._io.seek(_pos)
        return getattr(self, '_m_directory', None)


