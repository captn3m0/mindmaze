meta:
  id: mindmaze_idx
  title: Encarta 94 to 2005 MindMaze question index (MINDMAZE.IDX)
  file-extension: idx
  ks-version: 0.9
  endian: le
doc: |
  Sorts the records of MINDMAZE.DB into 36 buckets, one per category and
  level: 36 counts, then the entries of each bucket in turn.
params:
  - id: edition
    type: u2
    doc: Year in full, 1994 to 2005. Only 1994 differs.
seq:
  - id: counts
    type:
      switch-on: _root.is_short
      cases:
        true: u2
        false: u4
    repeat: expr
    repeat-expr: 36
  - id: buckets
    type: bucket(_index)
    repeat: expr
    repeat-expr: 36
instances:
  is_short:
    value: edition == 1994
types:
  bucket:
    params:
      - id: index
        type: s4
    seq:
      - id: entries
        type: entry
        repeat: expr
        repeat-expr: _root.counts[index]
    instances:
      category:
        value: index / 4
        enum: category
      level:
        value: index % 4 + 1
        doc: 1 to 4, as shown in the game.
  entry:
    seq:
      - id: question_id
        type:
          switch-on: _root.is_short
          cases:
            true: u2
            false: u4
        doc: 1-based position of the record in MINDMAZE.DB.
      - id: ofs_question
        type: u4
        doc: Byte offset of the record in MINDMAZE.DB.
enums:
  category:
    0: physical_science_and_technology
    1: life_science
    2: geography
    3: history
    4: social_science
    5: religion_and_philosophy
    6: art_language_and_literature
    7: performing_arts
    8: sports_hobbies_and_pets
