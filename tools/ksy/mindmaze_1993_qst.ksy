meta:
  id: mindmaze_1993_qst
  title: Encarta 93 MindMaze question bank (MINDMAZE.QST)
  file-extension: qst
  ks-version: 0.9
  encoding: ASCII
  endian: le
doc: |
  Question records back to back until the end of the file, sorted by
  category, level and subtopic. No wrong answers are stored: the game draws
  them from the other answers of the same category, level and subtopic.

  All text is ASCII but for seven bytes in six clues. The Visual Basic game
  shows the bytes unconverted, so as Windows-1252, where they are wrong
  (0xe9 for an o umlaut): the damage predates the file and its cause is unknown. The
  `glyph` type maps them to the characters the words need.
seq:
  - id: questions
    type: question
    repeat: eos
types:
  question:
    seq:
      - id: article_ref
        type: u4
      - id: category
        type: u1
        enum: category
      - id: subtopic
        type: u1
        doc: 1 to 15.
      - id: level
        type: u1
        doc: 1 to 4.
      - id: len_answer
        type: u1
      - id: answer
        type: str
        size: len_answer
      - id: len_raw_clue
        type: u1
      - id: raw_clue
        type: text
        size: len_raw_clue
    instances:
      clue:
        value: raw_clue.value
  text:
    seq:
      - id: raw
        size-eos: true
    instances:
      mapped:
        pos: 0
        type: mapped_text
      value:
        value: 'raw.max < 0x80 ? raw.to_s("ASCII") : mapped.glyphs.last.so_far'
  mapped_text:
    seq:
      - id: glyphs
        type: 'glyph(_index == 0 ? "" : glyphs[_index - 1].so_far)'
        repeat: eos
  glyph:
    params:
      - id: before
        type: str
    seq:
      - id: raw
        size: 1
    instances:
      code:
        value: raw[0]
      char:
        value: >-
          code == 0x9e ? "\u2014" :
          code == 0xa2 ? "\u00e2" :
          code == 0xad ? "\u00e8" :
          code == 0xe9 ? "\u00f6" :
          raw.to_s("ASCII")
        doc: Em dash, a circumflex, e grave and o umlaut.
      so_far:
        value: before + char
enums:
  category:
    1: physical_science_and_technology
    2: life_science
    3: geography
    4: history
    5: social_science
    6: religion_and_philosophy
    7: art_language_and_literature
    8: performing_arts
    9: sports_hobbies_and_pets
