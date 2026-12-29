meta:
  id: mindmaze_items
  title: MindMaze room item table inside the Encarta 96 to 2005 programs
  ks-version: 0.9
  endian: le
doc: |
  A run of records, one per door, wall, person or piece of furniture. The
  table is in the data section of the program; the pointers at `groups` in
  tools/releases.py lead to its parts. Coordinates are in a 636x301 view.
seq:
  - id: items
    type: item
    repeat: eos
types:
  item:
    seq:
      - id: ptr_name
        type: u4
        doc: Virtual address of the image name, NUL terminated.
      - id: x
        type: s4
      - id: y
        type: s4
      - id: reserved1
        size: 8
      - id: left
        type: s4
        doc: The hotspot, relative to x and y; all 0 for none.
      - id: top
        type: s4
      - id: right
        type: s4
      - id: bottom
        type: s4
      - id: unknown
        type: u4
      - id: zones
        type: u1
        repeat: expr
        repeat-expr: 7
        doc: Not 0 for each zone the item takes.
      - id: padding
        size: 1
      - id: flags
        type: u2
      - id: click
        type: u2
        doc: Click id.
      - id: reserved2
        size: 4
