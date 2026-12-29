meta:
  id: mindmaze_db
  title: Encarta 94 to 2005 MindMaze question bank (MINDMAZE.DB)
  file-extension: db
  ks-version: 0.9
  endian: le
doc: |
  Question records back to back until the end of the file, with no header.
  Category and level are not stored here but in MINDMAZE.IDX, which points
  at each record by offset: see mindmaze_idx.ksy.

  Nothing in the file tells the edition, so the caller has to. A wrong one
  can parse without an error and give wrong characters.

  Text may hold HTML entities (`&rsquo;`) and tags (`<it>`), left as they are.
params:
  - id: edition
    type: u2
    doc: Year in full, 1994 to 2005. 2003 has not been tested.
seq:
  - id: questions
    type: question
    repeat: eos
instances:
  is_short:
    value: edition == 1994
  is_windows_text:
    value: edition >= 1997 and edition <= 2002
    doc: Windows-1252 if true, otherwise code page 437.
  has_long_refs:
    value: edition >= 2001
types:
  question:
    seq:
      - id: type
        type:
          switch-on: _root.is_short
          cases:
            true: u2
            false: u4
        doc: 0 to 14 up to 96, 0xffffffff in 97 to 2002, 0 in 2004 and 2005.
      - id: len_raw_clue
        type:
          switch-on: _root.is_short
          cases:
            true: u2
            false: u4
      - id: raw_clue
        size: len_raw_clue
        terminator: 0
      - id: correct_answer
        type: answer
      - id: wrong_answers
        type: answer
        repeat: expr
        repeat-expr: 3
    instances:
      clue:
        value: '_root.is_windows_text ? raw_clue.to_s("windows-1252") : raw_clue.to_s("IBM437")'
  answer:
    seq:
      - id: len_raw_text
        type: u1
      - id: raw_text
        size: len_raw_text
        terminator: 0
        doc: Some editions have leftover memory after the NUL.
      - id: refid
        type: u4
        doc: Article reference. From 2001 an Encarta article id, 7615xxxxx.
      - id: unknown
        type: u2
        if: _root.has_long_refs
        doc: |
          In 2005 the same in all four answers of a question, and 1 in most.
          Perhaps the section of the correct answer's article with the clue.
    instances:
      text:
        value: '_root.is_windows_text ? raw_text.to_s("windows-1252") : raw_text.to_s("IBM437")'
