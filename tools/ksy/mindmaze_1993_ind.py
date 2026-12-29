# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class Mindmaze1993Ind(KaitaiStruct):
    """Record counts at three depths, then where each record of MINDMAZE.QST
    starts. Categories, levels and subtopics count from 0 in the formulas.
    """
    def __init__(self, _io, _parent=None, _root=None):
        super(Mindmaze1993Ind, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self._read()

    def _read(self):
        self.category_counts = []
        for i in range(9):
            self.category_counts.append(self._io.read_u4le())

        self.level_counts = []
        for i in range(9 * 4):
            self.level_counts.append(self._io.read_u4le())

        self.subtopic_counts = []
        for i in range((9 * 4) * 15):
            self.subtopic_counts.append(self._io.read_u4le())

        self.entries = []
        i = 0
        while not self._io.is_eof():
            self.entries.append(Mindmaze1993Ind.Entry(self._io, self, self._root))
            i += 1



    def _fetch_instances(self):
        pass
        for i in range(len(self.category_counts)):
            pass

        for i in range(len(self.level_counts)):
            pass

        for i in range(len(self.subtopic_counts)):
            pass

        for i in range(len(self.entries)):
            pass
            self.entries[i]._fetch_instances()


    class Entry(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(Mindmaze1993Ind.Entry, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.ofs_question_plus_one = self._io.read_u4le()


        def _fetch_instances(self):
            pass

        @property
        def ofs_question(self):
            if hasattr(self, '_m_ofs_question'):
                return self._m_ofs_question

            self._m_ofs_question = self.ofs_question_plus_one - 1
            return getattr(self, '_m_ofs_question', None)



