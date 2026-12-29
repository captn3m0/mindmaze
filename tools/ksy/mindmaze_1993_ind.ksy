meta:
  id: mindmaze_1993_ind
  title: Encarta 93 MindMaze question index (MINDMAZE.IND)
  file-extension: ind
  ks-version: 0.9
  endian: le
doc: |
  Record counts at three depths, then where each record of MINDMAZE.QST
  starts. Categories, levels and subtopics count from 0 in the formulas.
seq:
  - id: category_counts
    type: u4
    repeat: expr
    repeat-expr: 9
  - id: level_counts
    type: u4
    repeat: expr
    repeat-expr: 9 * 4
    doc: At category * 4 + level.
  - id: subtopic_counts
    type: u4
    repeat: expr
    repeat-expr: 9 * 4 * 15
    doc: At (category * 4 + level) * 15 + subtopic.
  - id: entries
    type: entry
    repeat: eos
types:
  entry:
    seq:
      - id: ofs_question_plus_one
        type: u4
    instances:
      ofs_question:
        value: ofs_question_plus_one - 1
