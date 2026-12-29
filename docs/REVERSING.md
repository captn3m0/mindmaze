# Reverse-engineering notes

Everything here was read from the Encarta 96 CD (archive.org item
`microsoft-encarta-96`), Win32 build `ENCARTA/ENC9632.EXE`
(image base 0x400000). Addresses are virtual addresses in that file.
No code or text from the game is stored in this repository; the asset
tool reads it from your ISO at build time.

## Files on the CD

| Path | What |
|---|---|
| `ENCARTA/ENC9632.EXE` | Encarta with MindMaze built in (MFC, PE32) |
| `ENCYC96/MINDMAZE.DB` | 9193 question records |
| `ENCYC96/MINDMAZE.IDX` | 36 counts, then (id, offset) pairs |
| `ENCYC96/MMBAG.M14` | Multimedia Viewer file system with art and sounds |
| `ENCYC96/MM/MIDI/*.MID` | music (INTRO, BGLOOP1-3, i-j transitions, QUESTION, ATRIUM, FINALET, G-FINAL) |

## Containers

- `MMBAG.M14`: WinHelp-style file system, magic 0x00035F3F, directory
  B+ tree magic 0x293B (`tools/ksy/viewer_filesystem.ksy`).
- `*.DI$`: KWAJ (method 3, LZ+Huffman) compressed 8-bit BMPs
  (`tools/kwaj.py`, byte-identical to libmspack). Cyan (0,255,255) is the
  transparent colour.
- `*.WAV`: MS ADPCM, 22050 Hz mono.
- MIDI files carry two copies of the music (MPC dual format): channels
  1-10 (extended) and 13-16 (base level). Play one set only.

## Questions

- DB record: u32 type, u32 clue length, clue, then 4 answers of
  (u8 length, text, article ref). The first answer is correct. The ref
  is 4 bytes up to 2000 and 6 from 2001. Specs are in `tools/ksy/`.
- Text is code page 437 in 96, 2004 and 2005 (0xF8 degree, 0xE3 pi,
  0x9C pound) and Windows-1252 in 97 to 2002. 2005 adds HTML entities,
  some of them nonstandard (`&zbreve;` for z with caron). 97 and later
  also mark up text with `<it>`, `<scp>`, `<sub>` and the like.
- IDX: 36 u32 counts, bucket = category*4 + level, then per bucket the
  (u32 question id, u32 DB offset) pairs.
- Categories (internal index): 0 Physical Science and Technology,
  1 Life Science, 2 Geography, 3 History, 4 Social Science,
  5 Religion and Philosophy, 6 Art Language and Literature,
  7 Performing Arts, 8 Sports. The UI lists them as resource strings
  0x7157-0x715f, whose radio order maps 1,2,3,0,4,5,6,7,8.
- Per player: answered bitmap by question id; a shuffled list of
  unanswered questions per (category, level) (0x458f99, 0x458ca0).
  "All areas" draws a random category from a per-level bag (0x4598cb).

## Random numbers

MSVC rand at 0x428468: `s = s*0x343fd + 0x269ec3; return (s>>16)&0x7fff`.

## Maze (0x467715, called as (10, 10, 40))

- Grid 10x10 of room pointers. Start: x = rand%10, y = 9.
- 40 carve steps. At each, count free neighbours (up, down, left,
  right). If none, or (fewer than 3 and more than 4 steps since the
  last jump and rand%100 < 40): jump to a random existing room.
  Otherwise pick rand%4 (0 up, 1 down, 2 right, 3 left) until free,
  move, create the room, set the door bit both ways.
- End room: last carved room. If it shares the start column or the
  start row, use the first room in row-major order instead. Then move
  up while the room has an up door, and set door bit 4 (stairs).
- Start room is marked visited. Each player has 5 matches.
- Room (0x34 bytes): [0] wall set, [1] floor (40 = none), [2] ceiling,
  [3] character (40 = none), +0x10 door bits, +0x18 opened doors,
  +0x20 small furniture bits, +0x28 front furniture bits, +0x30 visited.

## Room decoration (0x468ded)

- Stairs room: wall 0, no floor, ceiling, character or furniture.
- Else wall = rand%2, floor = rand%4, ceiling = rand%3.
- Zones (7 bytes): 6 = up door or stairs, 3 = right door, 2 = left door,
  4 = stairs. A character is placed only if the room has 2+ doors or is
  the start: 25 tries of rand%22 that do not overlap zones, then 25 tries
  with only zone 0 taken, else character 3.
- Character flag bits (low word of id field): 2 = no floor; 1 = keep
  door zones (otherwise they are cleared before adding the character's).
- If zone 0 is free: set zone 1 and try 25 times for one front item
  (bit set in +0x28). Then 5 rounds of: zone 0 taken, zone 1 free,
  25 tries for a new small item (+0x20).

## Item table (0x51d600, 72 records of 56 bytes)

Spec: `tools/ksy/mindmaze_items.ksy`.
name ptr, x, y, 0, 0, hotspot left, top, right, bottom (relative), flag,
7 zone bytes, pad, u32 (click id << 16 | flags), 0. Groups and counts at
0x51e5c0/0x51e5d8: doors 5 (N, S, E, W, stairs), floors 4, ceilings 3,
walls 2, characters 22, furniture 34. Coordinates are in a 636x301 view.

## Drawing order (0x4490cb)

Wall, floor, ceiling, doors, small furniture, character, front
furniture, south door again. Hotspots: small and front furniture,
character, doors. A player with award 5 sees ATRIUM.DI$ instead, as one
hotspot with id 0x1e.

## Clicks (0x4592a9)

0-3 door (question if not opened, else walk), 4 stairs (award check,
then a new maze), 7-28 character monologue, 0x1e final monologue
(character 29) then a random ending page, 0x1f-0x27 paintings
(offer an Encarta article; not ported).

## Answering (0x459355)

- Timer starts at 66 and counts down 1 per second to 0 (0x459a3c).
- Right: points = (level+1) * seconds left; open the door both ways;
  walk through; footstep sound rand%5.
- Wrong once: disable that choice. Wrong twice: show the right answer.
- After each question the turn passes to the next player (0x469e49).
- In the end room: "Click the stairs to continue your quest."

## Awards (0x51e5f8, 16-byte records)

name, image, min, max: No Award 0-2499, Pupil (ribbon) 2500,
Student (medal) 5000, Honor Student (ring) 10000, Scholar (trophy)
15000, Master Scholar 20000-32000. Checked when the stairs are clicked.

## Matches (0x4dc05c)

A match lights only if none is burning: MATCH1 sound, the map shows
every room for 8 seconds, then MATCH2.

## Story pages (0x51f008, 44-byte records)

Opening: OPEN1, OPEN2 in order. Ending: one random page of END1-6.

## Monologues

Table of string lists at 0x529204 + 4*id, counts at 0x529264 + 4*id,
ids 7-29. One random monologue per click (0x4dc7a7).

## Music (0x4dba62, 0x4dbc14)

Intro first. Then a random BGLOOP n (1-3). When a loop ends, pick a
different m, play `n-m.mid`, then BGLOOP m. During a question play
QUESTION.MID.

## Sounds (0x51d330)

35 names, the AMB files in string order (AMB1, AMB10-19, AMB2,
AMB20-23, AMB3-9) as ids 0-22, then BIRDS 23, DOOROPEN 24, FOOT1-5
25-29, KNOCK 30, MATCH1 31, MATCH2 32, RIGHT 33, WRONG 34. An ambient
timer fires every rand%30+8 seconds (0x458c40).

## Players

Registry/INI section `MindMaze96`, key `Player%u` = `score,award,name`.
Up to 5 players per game; "Tourist" is never saved.

## Strings

UI strings are RT_STRING resources 0x7149-0x717f in the exe.

## Later releases

- 2002, 2004 and 2005 keep the item table, speech tables and messages in
  the program with the same record layout, at other addresses. The group
  table follows the items at +0xF50 (96: +0xFC0). UI strings moved to
  the resource DLL with the same IDs; a few unused ones are gone.
- 2002 has one speech-table slot fewer, so its counts sit 0x5C after the
  pointers instead of 0x60. Verses spell line breaks as a literal `\n`.
- `MINDMAZE.ITS`/`.EIT` is an ITOL/ITLS archive that `7z` reads. Its
  `baggage/` holds bitmaps and sounds identical to the decompressed 96
  ones, and 5 MIDI files.
- 97, 98 and 99 have `MINDMAZE.DB`/`.IDX` with an `MMBAG.M*` archive; only
  their question banks are read so far.
- 99 is a UDF disc with the same files, its archive being `MMBAG.M21`.
- 93 wrong answers: `MINDMAZE.EXE` (VB2 p-code, segment 5 0x8ac8 and
  0xecc4) draws random answers from the question's category, level and
  subtopic, with replacement, until three differ from those shown. A
  group under four counts as four, running into the next records.
  Read with VBDIS3's `VBDIS2X.DAT` token table and the loader of
  github.com/dfl/ghidra-vb3; its art is in `GAMEUTIL.DLL` bitmaps.
- The single-disc 2000 and 2001 images tried carry no bank. The
  multi-disc sets have it in `ENCYC/` on the first disc (2000 Deluxe,
  2001 Reference Suite). 2000 is byte-identical to 98 and 99, and 2001
  to 2002.

## The 1993 game

- A Visual Basic program, `ENCYC/MM/VBEXE/MINDMAZE.EXE`, with its bank
  in `MINDMAZE.QST` and `.IND`. The 93 and 94 discs use High Sierra,
  the format before ISO 9660.
- QST record: u32 article ref, u8 category (1-9, in the order above),
  u8 subtopic, u8 level (1-4), then (u8 length, text) for the answer
  and for the clue. No wrong answers are stored.
- IND: 9 u32 record counts per category, then 36 per category and
  level. Its last u32s, one per record, are record offsets plus one.
- 94 has `MINDMAZE.DB`/`.IDX` in the same folder: 36 u16 counts, then
  (u16 id, u32 offset) pairs. A record is as in 96 but with a u16 type
  and a u16 clue length.
- `tools/mmz_questions.py` writes any bank as CSV (93 with the
  wrong-answer columns empty). The game cannot be built from these discs.
