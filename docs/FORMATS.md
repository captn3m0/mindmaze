# Asset pack formats

`tools/build_assets.py` reads your Encarta 96 CD (ISO image or a
directory copy) and writes one asset pack per target. Nothing from the
CD is stored in this repository. Two targets exist:

| Target | Used by | Screen | Images | Audio |
|---|---|---|---|---|
| `color` | SDL | 640x480 | 32-bit BMP with alpha, original scale | WAV s16le PCM |
| `mono` | Playdate | 400x240 | 1-bit PNG with alpha, scaled, dithered | WAV IMA ADPCM, 22050 Hz mono |
| `web` | SDL in a browser | 640x480 | RGBA PNG, original scale | WAV IMA ADPCM, 22050 Hz (music stereo) |

## Source files and checks

Read from the CD, case-insensitively, and refuse to continue if a SHA-1
differs (name the file and both hashes):

| CD path | SHA-1 |
|---|---|
| `ENCARTA/ENC9632.EXE` | 5e99d968914582bb5a15948ab3ff7e216ae3dcec |
| `ENCYC96/MINDMAZE.DB` | 1975ad809342b5a3fe3e03df7012997103f1c464 |
| `ENCYC96/MINDMAZE.IDX` | 81627eb187355d1ebb9bff56b75dab1e4872f3ba |
| `ENCYC96/MMBAG.M14` | 9984404582ca7016df0c8e94c755442e01ba6c06 |
| `ENCYC96/MM/MIDI/*.MID` | (not checked) |

Addresses and record layouts are in `REVERSING.md`.

## Pack layout

```
data/game.bin        room items and groups from the exe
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

## data/game.bin

Little-endian. Names are UTF-8 decoded from Windows-1252.

```
char  magic[4] = "MMZG"
u16   version = 2
u16   mono            1 for the mono target
u16   scene_w, scene_h      636x301 after scaling
u16   nitems = 72, then per item (0x51d600, 56-byte records):
        u8   len, char name[len]   image name, e.g. "NDOOR"
        i16  x, y       scaled position in the scene
        i16  hl, ht, hr, hb   scaled hotspot, relative to x, y
        u8   masked     the original's flag field
        u8   zones[7]
        u16  click_id   high half of the id field
        u16  flags      low half of the id field
u16   ngroups = 6, then { u16 first_item; u16 count }
        order: doors, floors, ceilings, walls, characters, furniture
```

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

- `category`: a category name from game.bin, case ignored.
- `level`: 1 to 4, as shown in the game.
- `answer` is always the correct choice; the game shuffles the four.
- Text is code page 437 in the DB, cut at its first NUL and trimmed.

The loader skips the first row, blank rows and rows with an unknown
category, a bad level or an empty field, and logs how many it skipped.
It accepts LF, CRLF or CR line ends, `,`, `;` or tab as the delimiter
(the one the header uses most) and quoted line breaks. Bytes that do
not form valid UTF-8 are read as Windows-1252. A row's index is its question
id; at most 10240 rows are read.

## Audio

- Sounds: MS ADPCM in the bag, decoded with ffmpeg. Colour: 16-bit PCM
  at the source rate. Mono: IMA ADPCM, 22050 Hz mono.
- MIDI: drop every event on channels 11 to 16 (the MPC base-level copy),
  keep tempo and meta events.
- Music (`SOUNDFONT=path.sf2`): render the filtered MIDI with fluidsynth,
  trim or pad to the exact MIDI length so loops are seamless,
  normalise peaks to -1 dBFS. Colour: 44100 Hz stereo 16-bit PCM.
  Mono: IMA ADPCM, 22050 Hz mono.
