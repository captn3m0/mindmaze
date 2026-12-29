# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class MindmazeDb(KaitaiStruct):
    """Question records back to back until the end of the file, with no header.
    Category and level are not stored here but in MINDMAZE.IDX, which points
    at each record by offset: see mindmaze_idx.ksy.
    
    Nothing in the file tells the edition, so the caller has to. A wrong one
    can parse without an error and give wrong characters.
    
    Text may hold HTML entities (`&rsquo;`) and tags (`<it>`), left as they are.
    """
    def __init__(self, edition, _io, _parent=None, _root=None):
        super(MindmazeDb, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self.edition = edition
        self._read()

    def _read(self):
        self.questions = []
        i = 0
        while not self._io.is_eof():
            self.questions.append(MindmazeDb.Question(self._io, self, self._root))
            i += 1



    def _fetch_instances(self):
        pass
        for i in range(len(self.questions)):
            pass
            self.questions[i]._fetch_instances()


    class Answer(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(MindmazeDb.Answer, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.len_raw_text = self._io.read_u1()
            self.raw_text = KaitaiStream.bytes_terminate(self._io.read_bytes(self.len_raw_text), 0, False)
            self.refid = self._io.read_u4le()
            if self._root.has_long_refs:
                pass
                self.unknown = self._io.read_u2le()



        def _fetch_instances(self):
            pass
            if self._root.has_long_refs:
                pass


        @property
        def text(self):
            if hasattr(self, '_m_text'):
                return self._m_text

            self._m_text = ((self.raw_text).decode(u"windows-1252") if self._root.is_windows_text else (self.raw_text).decode(u"IBM437"))
            return getattr(self, '_m_text', None)


    class Question(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(MindmazeDb.Question, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            _on = self._root.is_short
            if _on == False:
                pass
                self.type = self._io.read_u4le()
            elif _on == True:
                pass
                self.type = self._io.read_u2le()
            _on = self._root.is_short
            if _on == False:
                pass
                self.len_raw_clue = self._io.read_u4le()
            elif _on == True:
                pass
                self.len_raw_clue = self._io.read_u2le()
            self.raw_clue = KaitaiStream.bytes_terminate(self._io.read_bytes(self.len_raw_clue), 0, False)
            self.correct_answer = MindmazeDb.Answer(self._io, self, self._root)
            self.wrong_answers = []
            for i in range(3):
                self.wrong_answers.append(MindmazeDb.Answer(self._io, self, self._root))



        def _fetch_instances(self):
            pass
            _on = self._root.is_short
            if _on == False:
                pass
            elif _on == True:
                pass
            _on = self._root.is_short
            if _on == False:
                pass
            elif _on == True:
                pass
            self.correct_answer._fetch_instances()
            for i in range(len(self.wrong_answers)):
                pass
                self.wrong_answers[i]._fetch_instances()


        @property
        def clue(self):
            if hasattr(self, '_m_clue'):
                return self._m_clue

            self._m_clue = ((self.raw_clue).decode(u"windows-1252") if self._root.is_windows_text else (self.raw_clue).decode(u"IBM437"))
            return getattr(self, '_m_clue', None)


    @property
    def has_long_refs(self):
        if hasattr(self, '_m_has_long_refs'):
            return self._m_has_long_refs

        self._m_has_long_refs = self.edition >= 2001
        return getattr(self, '_m_has_long_refs', None)

    @property
    def is_short(self):
        if hasattr(self, '_m_is_short'):
            return self._m_is_short

        self._m_is_short = self.edition == 1994
        return getattr(self, '_m_is_short', None)

    @property
    def is_windows_text(self):
        """Windows-1252 if true, otherwise code page 437."""
        if hasattr(self, '_m_is_windows_text'):
            return self._m_is_windows_text

        self._m_is_windows_text =  ((self.edition >= 1997) and (self.edition <= 2002)) 
        return getattr(self, '_m_is_windows_text', None)


