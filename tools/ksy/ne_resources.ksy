meta:
  id: ne_resources
  title: Resource table of a 16-bit Windows program (NE)
  file-extension: [exe, dll]
  ks-version: 0.9
  endian: le
doc: |
  Only what leads to the resources, such as the 1993 MindMaze bitmaps in
  GAMEUTIL.DLL. Resource and type names are not read.
instances:
  ofs_ne:
    pos: 0x3c
    type: u4
  ne_magic:
    pos: ofs_ne
    contents: NE
  ofs_resource_table:
    pos: ofs_ne + 0x24
    type: u2
    doc: Relative to the NE header.
  resource_table:
    pos: ofs_ne + ofs_resource_table
    type: resource_table
types:
  resource_table:
    seq:
      - id: align_shift
        type: u2
        doc: Offsets and sizes are in units of 1 << align_shift bytes.
      - id: groups
        type: group
        repeat: until
        repeat-until: _.type_id == 0
  group:
    seq:
      - id: type_id
        type: u2
        doc: 0x8000 + the type (2 is a bitmap), or the offset of a name.
      - id: num_resources
        type: u2
        if: type_id != 0
      - id: reserved
        type: u4
        if: type_id != 0
      - id: resources
        type: resource
        repeat: expr
        repeat-expr: num_resources
        if: type_id != 0
  resource:
    seq:
      - id: ofs_shifted
        type: u2
      - id: len_shifted
        type: u2
      - id: flags
        type: u2
      - id: id
        type: u2
        doc: 0x8000 + the number, or the offset of a name.
      - id: reserved
        type: u4
    instances:
      data:
        io: _root._io
        pos: ofs_shifted << _root.resource_table.align_shift
        size: len_shifted << _root.resource_table.align_shift
