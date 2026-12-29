# Asset pack formats

`tools/build_assets.py` reads your Encarta disc (ISO image or a
directory copy) and writes one asset pack per target. Nothing from the
CD is stored in this repository. Two targets exist:

| Target | Used by | Screen | Images | Audio |
|---|---|---|---|---|
| `color` | SDL | 640x480 | 32-bit BMP with alpha, original scale | WAV s16le PCM |
| `mono` | Playdate | 400x240 | 1-bit PNG with alpha, scaled, dithered | WAV IMA ADPCM, 22050 Hz mono |
| `web` | SDL in a browser | 640x480 | RGBA PNG, original scale | WAV IMA ADPCM, 22050 Hz (music stereo) |

## Source files and checks

Read from the disc, case-insensitively, and refuse to continue if a SHA-1
differs (name the file and both hashes). The release is picked by which
program and art archive are present; addresses and hashes are in
`tools/releases.py`.

| Release | Program files | Art and sound | Music |
|---|---|---|---|
| 96 | `ENCARTA/ENC9632.EXE` | `ENCYC96/MMBAG.M14` | `ENCYC96/MM/MIDI` |
| 2002 | `ENC2002.EXE`, `ENCR2002.DLL` | `MINDMAZE.ITS` | in the archive |
| 2004 | `ENCARTA.EXE`, `ENCARTAR.DLL` | `MINDMAZE.ITS` | in the archive |
| 2005 | `ENCARTA.EXE`, `ENCARTAR.DLL` | `MINDMAZE.EIT` | in the archive |

After 96 everything is under `EE/ENCARTA`, the question bank included.
The hashes for 96:

| CD path | SHA-1 |
|---|---|
| `ENCARTA/ENC9632.EXE` | 5e99d968914582bb5a15948ab3ff7e216ae3dcec |
| `ENCYC96/MINDMAZE.DB` | 1975ad809342b5a3fe3e03df7012997103f1c464 |
| `ENCYC96/MINDMAZE.IDX` | 81627eb187355d1ebb9bff56b75dab1e4872f3ba |
| `ENCYC96/MMBAG.M14` | 9984404582ca7016df0c8e94c755442e01ba6c06 |
| `ENCYC96/MM/MIDI/*.MID` | (not checked) |

2002 and later archives hold INTRO, BGLOOP1-3 and QUESTION only, so the
other tracks are left out of the pack.

Addresses and record layouts are in `REVERSING.md`.

## Pack layout

```
data/items.csv       room items from the exe
data/ui.txt          UI strings and messages from the exe
data/speech/NN.txt   what character NN says
data/story.txt       story page text, OCR'd from the page images
data/questions.csv   question bank
img/<NAME>.<ext>     every *.DI$ in MMBAG.M14, NAME without ".DI$"
snd/<NAME>.wav       every *.WAV in MMBAG.M14, NAME without ".WAV"
mus/<NAME>.wav       rendered music, only when a soundfont is given
mid/<NAME>.mid       music as MIDI with channels 11-16 removed
launcher/            mono only: card.png 350x155, icon.png 32x32,
                     launchImage.png 400x240, 1-bit, from TITLESCR and NDOOR
```

Music names: INTRO, BGLOOP1, BGLOOP2, BGLOOP3, 1-2, 1-3, 2-1, 2-3, 3-1,
3-2, QUESTION, ATRIUM, FINALET, G-FINAL.

## Scaling (mono target)

Three scale classes. Images are resized with a good filter, then
positions and sizes are `round(v * s)`.

| Class | Images | Scale |
|---|---|---|
| scene | all others | 400/636 |
| screen | TITLESCR, LOGONSCR | 240/437 |
| page | OPEN1, OPEN2, END1-END6 | 400/436 |

The colour target keeps scale 1 for every class.

## Transparency and dithering

- Pixels exactly RGB (0,255,255) are transparent. Build the alpha mask
  before scaling or dithering; scale the mask separately and threshold
  it at 50%.
- Mono: convert to grey (luma), apply a mild contrast curve, then
  Atkinson error diffusion over opaque pixels only. Write a 1-bit PNG
  with alpha (`pdc` turns it into a `.pdi`).

## data/items.csv

Like questions.csv: UTF-8 with a BOM, CRLF, a header row. One row per
item of the table at 0x51d600, positions scaled like the images:

```
group,name,x,y,left,top,right,bottom,zones,click,flags
doors,NDOOR,273,72,18,16,92,131,1 6,0,0
```

- `group`: doors (N, S, E, W, stairs), floors, ceilings, walls,
  characters or furniture. Rows keep their order within a group.
  FLATPIC and FLATPIC2, outside every group, are left out.
- `name`: the image. `x`, `y`: position in the scene.
- `left` to `bottom`: the hotspot relative to x, y; all 0 for none.
- `zones`: the zones the item takes, 0 to 6, separated by spaces.
- `click`: click id, high half of the id field. `flags`: low half.

Every group needs a row, with 5 doors and at most 64 furniture. The
scene is the size of the first wall image (636x301 before scaling).

## Text files

UTF-8 with LF line ends; a BOM, CRLF and CR are read too, and spaces at
a line end are ignored. Text keeps the exe's wording, with `\r\n` as `\n`.

- `data/ui.txt`: one `KEY = text` per line, KEY in hex. Keys 7149 to
  717f are the RT_STRING resources; 51d2b8 (new award), 51efa0 (no
  questions left) and 51ef80 (database) are C strings from `.data`.
- `data/speech/NN.txt`: the lines of speaker NN, 07 to 29 (the
  characters' click ids; 29 speaks in the atrium), separated by a blank
  line. A line may span several lines.
- `data/story.txt`: a `[IMAGE]` line starts the text for that page;
  paragraphs are separated by a blank line, and a paragraph written as
  `*...*` is the narration that the original sets in bold.

Category names, the awards with their images and score ranges, the
opening and ending page lists and the sound names (table 0x51d330) are
in the code: `src/core/data.c` and `src/core/sounds.h`.

## data/questions.csv

UTF-8 with a BOM, CRLF line endings, RFC 4180 quoting. One header row,
then one question per row, in IDX bucket order:

```
category,level,question,answer,wrong1,wrong2,wrong3
History,1,"Queen of the United Kingdom ...",Victoria,Mary I,Elizabeth I,...
```

- `category`: one of the 9 names in `src/core/data.c`, case ignored.
- `level`: 1 to 4, as shown in the game.
- `answer` is always the correct choice; the game shuffles the four.
- DB text is cut at its first NUL and trimmed (encodings in `REVERSING.md`).

The loader skips the first row, blank rows and rows with an unknown
category, a bad level or an empty field, and logs how many it skipped.
It accepts LF, CRLF or CR line ends, `,`, `;` or tab as the delimiter
(the one the header uses most) and quoted line breaks. Bytes that do
not form valid UTF-8 are read as Windows-1252. A row's index is its question
id; at most 49152 rows are read.

### Editions

With `--banks DIR` the builder merges `DIR/<year>/MINDMAZE.DB` and
`.IDX` (year as `94` or `2002`) with the disc's own bank. Identical rows
are stored once and an eighth column, `editions`, lists the years that
have the row, plus `*` on the newest wording of each clue and answer,
which is what "All" plays.

93 stores no wrong answers. Its rows leave `wrong1`-`wrong3` empty and
add a `pool` column, `back:size`: the run of `size` rows starting `back`
rows above, from whose answers three wrong ones are drawn each time the
question is asked. "All" does not include 93.
Without the column the game shows no edition choice. `make` passes
`BANKS=orig/releases` when that folder exists.

## Audio

- Sounds: MS ADPCM in the bag, decoded with ffmpeg. Colour: 16-bit PCM
  at the source rate. Mono: IMA ADPCM, 22050 Hz mono.
- MIDI: drop every event on channels 11 to 16 (the MPC base-level copy),
  keep tempo and meta events.
- Music (`SOUNDFONT=path.sf2`): render the filtered MIDI with fluidsynth,
  trim or pad to the exact MIDI length so loops are seamless,
  normalise peaks to -1 dBFS. Colour: 44100 Hz stereo 16-bit PCM.
  Mono: IMA ADPCM, 22050 Hz mono.

## 1993 theme

`tools/mmz_theme93.py` reads the bitmaps of the 16-bit `GAMEUTIL.DLL` and writes
`data/items93.csv` (same columns as `items.csv`), `img/93-*` and `mus/93-*`.
The 465x185 rooms are scaled into the 636x301 scene with black bars. When the
table is present, edition 1993 swaps to it and redecorates the maze. Which MIDI
plays where is a guess, apart from GYPSY as the intro.

## Kaitai Struct specs

`tools/ksy/` has the [Kaitai Struct](https://kaitai.io/) specs of the
question banks: `mindmaze_db` and `mindmaze_idx` for 94 to 2005, which
take the edition's year, and `mindmaze_1993_qst` and `mindmaze_1993_ind`.
Others cover the art archive (`viewer_filesystem`), the room items in the
program (`mindmaze_items`) and the 1993 bitmaps (`ne_resources`). The Python
parsers generated from them are kept there too and used by the tools.
After changing a spec run `make ksy`, which needs `kaitai-struct-compiler`
0.11 (or set `KSC=`).
