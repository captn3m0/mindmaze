meta:
  id: viewer_filesystem
  title: Multimedia Viewer and WinHelp file system (MMBAG.M14)
  file-extension: [m14, mvb, hlp]
  ks-version: 0.9
  encoding: windows-1252
  endian: le
doc: |
  Files listed by name in a B+ tree directory. To list them, start at
  `root_page`, take `index.first_child` for each level but the last, then
  follow `leaf.next_page` until it is -1.
seq:
  - id: magic
    contents: [0x3f, 0x5f, 0x03, 0x00]
  - id: ofs_directory
    type: s4
  - id: ofs_free_list
    type: s4
  - id: len_filesystem
    type: u4
instances:
  directory:
    pos: ofs_directory
    type: directory
types:
  file_header:
    seq:
      - id: len_reserved
        type: s4
        doc: Space taken by the file, this header included.
      - id: len_contents
        type: s4
      - id: flags
        type: u1
  file:
    seq:
      - id: header
        type: file_header
      - id: contents
        size: header.len_contents
  directory:
    seq:
      - id: header
        type: file_header
      - id: magic
        contents: [0x3b, 0x29]
      - id: flags
        type: u2
      - id: len_page
        type: u2
      - id: key_format
        size: 16
      - id: unknown
        size: 4
      - id: root_page
        type: s2
      - id: reserved
        type: s2
        doc: -1
      - id: num_pages
        type: s2
      - id: num_levels
        type: s2
      - id: num_files
        type: s4
      - id: pages
        type: page
        size: len_page
        repeat: expr
        repeat-expr: num_pages
  page:
    instances:
      index:
        pos: 0
        type: index_page
      leaf:
        pos: 0
        type: leaf_page
  index_page:
    seq:
      - id: unused
        type: s2
      - id: num_entries
        type: s2
      - id: first_child
        type: s2
  leaf_page:
    seq:
      - id: unused
        type: s2
      - id: num_entries
        type: s2
      - id: prev_page
        type: s2
      - id: next_page
        type: s2
      - id: entries
        type: entry
        repeat: expr
        repeat-expr: num_entries
  entry:
    seq:
      - id: name
        type: strz
      - id: ofs_file
        type: s4
    instances:
      file:
        io: _root._io
        pos: ofs_file
        type: file
