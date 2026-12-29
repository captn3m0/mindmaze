# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO
from enum import IntEnum


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class MindmazeIdx(KaitaiStruct):
    """Sorts the records of MINDMAZE.DB into 36 buckets, one per category and
    level: 36 counts, then the entries of each bucket in turn.
    """

    class Category(IntEnum):
        physical_science_and_technology = 0
        life_science = 1
        geography = 2
        history = 3
        social_science = 4
        religion_and_philosophy = 5
        art_language_and_literature = 6
        performing_arts = 7
        sports_hobbies_and_pets = 8
    def __init__(self, edition, _io, _parent=None, _root=None):
        super(MindmazeIdx, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self.edition = edition
        self._read()

    def _read(self):
        self.counts = []
        for i in range(36):
            _on = self._root.is_short
            if _on == False:
                pass
                self.counts.append(self._io.read_u4le())
            elif _on == True:
                pass
                self.counts.append(self._io.read_u2le())

        self.buckets = []
        for i in range(36):
            self.buckets.append(MindmazeIdx.Bucket(i, self._io, self, self._root))



    def _fetch_instances(self):
        pass
        for i in range(len(self.counts)):
            pass
            _on = self._root.is_short
            if _on == False:
                pass
            elif _on == True:
                pass

        for i in range(len(self.buckets)):
            pass
            self.buckets[i]._fetch_instances()


    class Bucket(KaitaiStruct):
        def __init__(self, index, _io, _parent=None, _root=None):
            super(MindmazeIdx.Bucket, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self.index = index
            self._read()

        def _read(self):
            self.entries = []
            for i in range(self._root.counts[self.index]):
                self.entries.append(MindmazeIdx.Entry(self._io, self, self._root))



        def _fetch_instances(self):
            pass
            for i in range(len(self.entries)):
                pass
                self.entries[i]._fetch_instances()


        @property
        def category(self):
            if hasattr(self, '_m_category'):
                return self._m_category

            self._m_category = KaitaiStream.resolve_enum(MindmazeIdx.Category, self.index // 4)
            return getattr(self, '_m_category', None)

        @property
        def level(self):
            """1 to 4, as shown in the game."""
            if hasattr(self, '_m_level'):
                return self._m_level

            self._m_level = self.index % 4 + 1
            return getattr(self, '_m_level', None)


    class Entry(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(MindmazeIdx.Entry, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            _on = self._root.is_short
            if _on == False:
                pass
                self.question_id = self._io.read_u4le()
            elif _on == True:
                pass
                self.question_id = self._io.read_u2le()
            self.ofs_question = self._io.read_u4le()


        def _fetch_instances(self):
            pass
            _on = self._root.is_short
            if _on == False:
                pass
            elif _on == True:
                pass


    @property
    def is_short(self):
        if hasattr(self, '_m_is_short'):
            return self._m_is_short

        self._m_is_short = self.edition == 1994
        return getattr(self, '_m_is_short', None)


