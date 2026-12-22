# MindMaze for Playdate and desktop

A port of MindMaze, the trivia castle game inside Microsoft Encarta 96,
to the Playdate and to desktops through SDL3. The rules come from the
game itself: the castle generator, room decoration, question picking,
scoring, awards, matches and music sequencing were read from
`ENC9632.EXE` (see `docs/REVERSING.md`), and the art, sounds, music,
questions and text are converted from your own Encarta 96 CD at build
time. This repository holds no art, audio, questions or game text,
only a few names and numbers in the code: categories, awards, sounds.

## What you need

- Your Encarta 96, 2002, 2004 or 2005 disc (the first disc of a set) as
  an ISO image or a copied directory. The tool detects the release,
  checks the SHA-1 of its MindMaze files and refuses other versions (see
  `docs/FORMATS.md`). 2002 and later also need `7z`, have their own
  question banks, and ship only 5 of the 14 music tracks: there are no
  transitions, and the atrium and ending are silent.
- `uv`, `ffmpeg`. For music, `fluidsynth` and a General MIDI soundfont,
  for example GeneralUser GS. Without a soundfont the game runs silent
  apart from sound effects.
- Desktop: a C compiler, SDL3 and SDL3_ttf (`pkg-config sdl3 sdl3-ttf`),
  and a serif TrueType font (found with `fc-match serif`).
- Playdate: the Playdate SDK 3.1 or newer (`PLAYDATE_SDK_PATH` or
  `/opt/playdate-sdk`) and `arm-none-eabi-gcc` for the device build.
- Web: Emscripten (`emcc`, with its `sdl3` port, which it downloads on
  first use) and `ffmpeg` with libvorbis. `optipng` is used when found.

## Building

```sh
make assets ISO=/path/to/encarta96.iso SOUNDFONT=/path/to/GM.sf2
make sdl        # build/sdl/mindmaze
make run-sdl    # desktop, colour, 640x480 scaled to the window
make pdx        # build/MindMaze.pdx, simulator and device
make run-pd     # opens the Playdate Simulator
make deploy-pd  # copies to a USB-connected Playdate and starts it
make web        # build/web/index.html, about 8 MB in all
make run-web    # serves it on http://localhost:8000/
```

`CD=/path/to/cd` replaces `ISO=` for a copied disc. `make assets`
writes three packs: `build/pack/color` (original art, 44.1 kHz music,
about 94 MB), `build/pack/web` (PNG art, 22 kHz IMA ADPCM audio,
17 MB; `make web` turns the audio into OGG) and `build/pack/mono` (scaled and dithered to 1 bit, with a
launcher card, about 9 MB). `make pdx` bundles the mono pack.
`SOUNDFONT` defaults to the first `orig/soundfont/*.sf2`.
Each pack's questions are in `data/questions.csv`, which any
spreadsheet can open and edit, and the game's text is in
`data/ui.txt`, `data/speech/` and `data/story.txt` (`docs/FORMATS.md`).

`make web` writes plain files, not one bundle: `pack/` holds the data,
art and fonts, listed in `manifest.json`, and the audio stays as OGG
Vorbis that the browser streams. Browsers without OGG Vorbis play
silently. Text uses the system serif font stack; only the Fraktur
font is shipped. The live build is at https://captnemo.in/mindmaze/play/.

To put the game on a Playdate, open the bundle in the Simulator and use
Device, Upload Game to Device, as the SDK documentation describes.

## Editions

Other releases' question banks can be added to a pack: put each one's
`MINDMAZE.DB` and `.IDX` (1993: `.QST` and `.IND`) in
`orig/releases/<year>/` and rebuild (or set
`BANKS=`). The game then offers an Edition choice, a year or All: in the
side panel on desktop and web, and in the system menu on the Playdate.
It applies to all players and is saved.

On desktop and web, question cards carry the Encarta icon from your disc;
hover over it to see which editions have that question.

With the 1993 files in `orig/releases/93/cd/`, choosing 1993 also switches the
desktop and web builds to the 1993 rooms, characters, paintings and music.
Playdate keeps the usual art.

## Playing

You are summoned to a cursed castle. Every closed door asks a timed
multiple-choice question; a right answer opens it, scoring
(level + 1) x seconds left from 66. A wrong answer greys that choice
out; a second wrong answer shows the right one and the door stays shut.
Find the stairs on each 10x10 floor to climb to a new one, collecting
awards at 2,500, 5,000, 10,000, 15,000 and 20,000 points. At 20,000
you are a Master Scholar and the curse is broken. Up to five players
take turns, each with their own castle.

| | Playdate | Desktop |
|---|---|---|
| Choose door, person, answer | d-pad | arrows or mouse |
| Open, answer, OK | A | Enter, Space, Z or click |
| Map, level, area, matches | B opens the panel | always shown below the room |
| Back, close | B | Escape, Backspace or X |
| Scroll long text | crank or up/down | wheel or up/down |
| Sound, music | system menu "Audio" | F1, F2 |
| Title screen | system menu "Restart" | F10 |
| New player's name | system keyboard | type, Enter, Esc |

Click people in rooms to hear them. As in the original, a player who
completes the quest is sent home: their name leaves the saved roster. A match shows the whole floor
plan for eight seconds; you have five per floor.

## Differences from the original

- The paintings offered to open Encarta articles. Here, confirming
  opens a random Wikipedia article from a category for that subject
  (`article_cats` in `src/core/game.c`). On the Playdate they are not clickable.
- The original never plays `ATRIUM`, `FINALET`, `G-FINAL` or `KNOCK`.
  Here the atrium and ending use the three tunes, and closed doors
  knock. The placement is a guess.
- Music is mixed at half volume, and sound effects are scaled up, so
  footsteps are not lost under the music.
- New players type their name on the Playdate's system keyboard or a
  real keyboard; the core falls back to a letter grid elsewhere.
- On the Playdate the opening and ending pages scroll, and text uses
  the SDK's Roobert and Asheville fonts.
- Desktop and web text use a system serif font instead of the Windows
  fonts.

## For developers

| Path | What |
|---|---|
| `src/core/` | portable C99 game: data, maze, quiz, audio, UI, screens |
| `src/core/plat.h` | the platform interface (`docs/PLATFORM.md`) |
| `src/sdl/` | SDL3 backend, with headless mode and scripted input |
| `src/playdate/` | Playdate backend |
| `tools/` | asset pack builder, inspectors and old question bank reader (`docs/FORMATS.md`) |
| `tests/` | core unit tests, backend smoke tests, stand-in core |
| `third_party/playghost` | headless Playdate host for `make test-pd` (submodule) |

```sh
make test-core              # maze invariants, question bank, quiz
make test-sdl               # headless runs with screenshots
make test-pd                # builds the playghost submodule, needs the SDK
make deploy-pd              # copy to a USB-connected Playdate and run it
uv run tools/pack_info.py build/pack/mono
build/sdl/mindmaze --headless --script FILE --shots DIR --seed N
build/sdl/mindmaze --mono --lcd   # Playdate screen, fonts and art on desktop
```

On a Playdate, an `autorun.txt` in the game's data folder
(`Data/in.captnemo.mindmaze/`) scripts captures: `seed N`, `state NAME`
(title, roster, room, atrium, map, question, talk, scroll, ending),
`wait FRAMES`, `shot NAME` (writes `shots/NAME.pbm`) and `quit`. Turn the
files into site images with `uv run --with pillow tools/pbm_png.py IN OUT`.

A new backend implements `plat.h` and calls `game_init` and
`game_frame`; the core adapts to the screen size and to colour or
mono. `STUB=1` builds a backend against `tests/stub/game_stub.c`.

## Licence

No licence has been chosen for this code yet. MindMaze and Encarta are
Microsoft's. The asset packs you build contain
converted Microsoft material from your copy: keep them to yourself.
