# This is a generated file! Please edit source .ksy file and use kaitai-struct-compiler to rebuild
# type: ignore

import kaitaistruct
from kaitaistruct import KaitaiStruct, KaitaiStream, BytesIO
from enum import IntEnum


if getattr(kaitaistruct, 'API_VERSION', (0, 9)) < (0, 11):
    raise Exception("Incompatible Kaitai Struct Python API: 0.11 or later is required, but you have %s" % (kaitaistruct.__version__))

class Mindmaze1993Qst(KaitaiStruct):
    """Question records back to back until the end of the file, sorted by
    category, level and subtopic. No wrong answers are stored: the game draws
    them from the other answers of the same category, level and subtopic.
    
    All text is ASCII but for seven bytes in six clues. The Visual Basic game
    shows the bytes unconverted, so as Windows-1252, where they are wrong
    (0xe9 for an o umlaut): the damage predates the file and its cause is unknown. The
    `glyph` type maps them to the characters the words need.
    """

    class Category(IntEnum):
        physical_science_and_technology = 1
        life_science = 2
        geography = 3
        history = 4
        social_science = 5
        religion_and_philosophy = 6
        art_language_and_literature = 7
        performing_arts = 8
        sports_hobbies_and_pets = 9
    def __init__(self, _io, _parent=None, _root=None):
        super(Mindmaze1993Qst, self).__init__(_io)
        self._parent = _parent
        self._root = _root or self
        self._read()

    def _read(self):
        self.questions = []
        i = 0
        while not self._io.is_eof():
            self.questions.append(Mindmaze1993Qst.Question(self._io, self, self._root))
            i += 1



    def _fetch_instances(self):
        pass
        for i in range(len(self.questions)):
            pass
            self.questions[i]._fetch_instances()


    class Glyph(KaitaiStruct):
        def __init__(self, before, _io, _parent=None, _root=None):
            super(Mindmaze1993Qst.Glyph, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self.before = before
            self._read()

        def _read(self):
            self.raw = self._io.read_bytes(1)


        def _fetch_instances(self):
            pass

        @property
        def char(self):
            """Em dash, a circumflex, e grave and o umlaut."""
            if hasattr(self, '_m_char'):
                return self._m_char

            self._m_char = (u"\u2014" if self.code == 158 else (u"\342" if self.code == 162 else (u"\350" if self.code == 173 else (u"\366" if self.code == 233 else (self.raw).decode(u"ASCII")))))
            return getattr(self, '_m_char', None)

        @property
        def code(self):
            if hasattr(self, '_m_code'):
                return self._m_code

            self._m_code = KaitaiStream.byte_array_index(self.raw, 0)
            return getattr(self, '_m_code', None)

        @property
        def so_far(self):
            if hasattr(self, '_m_so_far'):
                return self._m_so_far

            self._m_so_far = self.before + self.char
            return getattr(self, '_m_so_far', None)


    class MappedText(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(Mindmaze1993Qst.MappedText, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.glyphs = []
            i = 0
            while not self._io.is_eof():
                self.glyphs.append(Mindmaze1993Qst.Glyph((u"" if i == 0 else self.glyphs[i - 1].so_far), self._io, self, self._root))
                i += 1



        def _fetch_instances(self):
            pass
            for i in range(len(self.glyphs)):
                pass
                self.glyphs[i]._fetch_instances()



    class Question(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(Mindmaze1993Qst.Question, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.article_ref = self._io.read_u4le()
            self.category = KaitaiStream.resolve_enum(Mindmaze1993Qst.Category, self._io.read_u1())
            self.subtopic = self._io.read_u1()
            self.level = self._io.read_u1()
            self.len_answer = self._io.read_u1()
            self.answer = (self._io.read_bytes(self.len_answer)).decode(u"ASCII")
            self.len_raw_clue = self._io.read_u1()
            self._raw_raw_clue = self._io.read_bytes(self.len_raw_clue)
            _io__raw_raw_clue = KaitaiStream(BytesIO(self._raw_raw_clue))
            self.raw_clue = Mindmaze1993Qst.Text(_io__raw_raw_clue, self, self._root)


        def _fetch_instances(self):
            pass
            self.raw_clue._fetch_instances()

        @property
        def clue(self):
            if hasattr(self, '_m_clue'):
                return self._m_clue

            self._m_clue = self.raw_clue.value
            return getattr(self, '_m_clue', None)


    class Text(KaitaiStruct):
        def __init__(self, _io, _parent=None, _root=None):
            super(Mindmaze1993Qst.Text, self).__init__(_io)
            self._parent = _parent
            self._root = _root
            self._read()

        def _read(self):
            self.raw = self._io.read_bytes_full()


        def _fetch_instances(self):
            pass
            _ = self.mapped
            if hasattr(self, '_m_mapped'):
                pass
                self._m_mapped._fetch_instances()


        @property
        def mapped(self):
            if hasattr(self, '_m_mapped'):
                return self._m_mapped

            _pos = self._io.pos()
            self._io.seek(0)
            self._m_mapped = Mindmaze1993Qst.MappedText(self._io, self, self._root)
            self._io.seek(_pos)
            return getattr(self, '_m_mapped', None)

        @property
        def value(self):
            if hasattr(self, '_m_value'):
                return self._m_value

            self._m_value = ((self.raw).decode(u"ASCII") if KaitaiStream.byte_array_max(self.raw) < 128 else self.mapped.glyphs[-1].so_far)
            return getattr(self, '_m_value', None)



