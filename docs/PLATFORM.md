# Platform interface

The game is a portable C99 core (`src/core/`) that never includes a
platform header. A backend (`src/sdl/`, `src/playdate/`) implements
`src/core/plat.h` and drives `src/core/game.h`. The core may use the C
standard library (`malloc`, `string.h`, `stdio.h` formatting into
buffers), nothing else.

## Frame loop

- The backend calls `game_init()` once after its own setup; a non-zero
  return is fatal (log it and show an error screen or exit).
- Every frame it fills a `PlatInput` and calls
  `game_frame(&in, dt_ms)`. The core draws the entire screen when it
  returns 1 and leaves the previous frame untouched when it returns 0
  (Playdate: return that value from the update callback).
- `game_pause()` / `game_resume()` on focus loss, the Playdate system
  menu, and similar. `game_command()` for menu items: sound effects,
  music, back to title, show map. `game_option(cmd)` returns the current
  on/off state for toggles. `game_editions()`, `game_edition_name()`,
  `game_edition()` and `game_set_edition()` drive a native edition menu.
- Target 30 frames a second. The core times everything from `dt_ms`.

## Input

- `held` is the button mask now, `pressed` the buttons that went down
  since the previous frame. Map keyboards so that arrows are the d-pad,
  Z / Enter / Space are A, X / Backspace / Escape are B, Tab or M is
  MENU. Game controllers: d-pad, south button A, east button B, start
  MENU.
- Pointer: `pointer_valid` when a mouse or touch position is known,
  `px, py` in screen pixels, `clicked` for one frame on the release of
  the primary button inside the window.
- Crank: `crank_delta` in degrees since the last frame, `crank_docked`.
  Backends without a crank leave both 0; a mouse wheel may feed
  `crank_delta` (15 degrees per notch).

## Screen

- `plat_info()` reports the screen size the core draws to, whether it is
  `mono` (only black, white and the grey dither colours exist), and
  whether a pointer, crank and `has_browser` exist (without a browser
  the paintings are not clickable), and `native_menu` (the backend
  offers the edition choice itself, so the core draws no dropdown).
  Playdate: 400x240, mono, crank.
  SDL: 640x480 logical, colour, pointer, scaled to the window with
  letterboxing (integer scale when it fits).
- Coordinates are screen pixels, origin top left. The core never scales
  images; the asset pack is built for the screen (see FORMATS.md).
- `Color` values are roles. Colour backends use the RGB values below;
  mono backends map them to the listed fill.

| Color | RGB | Mono |
|---|---|---|
| BLACK | 000000 | black |
| WHITE | ffffff | white |
| GREY25 | 404040 | 25% white dither |
| GREY50 | 808080 | 50% dither |
| GREY75 | c0c0c0 | 75% white dither |
| PARCHMENT | d9d6c5 | white |
| INK | 202020 | black |
| RED | 972938 | black |
| GOLD | a09683 | 50% dither |
| HILITE | ebeae1 | white |

RED, GOLD, PARCHMENT and HILITE are the original game's own pens.

- `plat_set_clip` restricts every draw call until `plat_clear_clip`.
- `plat_set_cursor(clickable)` is called once a frame on pointer
  platforms: show a hand (pointer) cursor while 1, the arrow while 0.
  Backends without a pointer ignore it.
- `plat_frame_rect` draws a border of `thickness` pixels inside the
  rectangle. `plat_line` draws a line of that width.

## Images

- `plat_image_load("DUKE1")` loads `img/DUKE1` from the asset pack in
  the backend's own format and returns NULL if it is missing (log once).
  Images carry a transparency mask: transparent pixels are not drawn.
- The core keeps the pointer until `plat_image_free`. Loading the same
  name twice may return two handles or a shared one; both must be freed.

## Text

- Strings are UTF-8 with explicit byte length (`len < 0` means
  NUL-terminated). Fonts are roles:
  - `FONT_SMALL`: HUD labels, about 8 to 10 px on the Playdate.
  - `FONT_BODY`: questions and monologues, readable: about 12 to 14 px
    on the Playdate, 16 px on SDL.
  - `FONT_BOLD`: answers and buttons.
  - `FONT_TITLE`: headings.
  - `FONT_ITALIC`: the story pages' narration, same size as BODY,
    italic or oblique; fall back to BODY if there is none.
  - `FONT_OLD`: the quoted article on the story pages, blackletter
    ("Old English letters") where available, else BODY.
  - `FONT_INITIAL`: the article's drop cap, about three BODY lines tall;
    the core skips the drop cap when it is under two lines tall.
- Mono backends must draw the button glyphs Ⓐ and Ⓑ (U+24B6, U+24B7)
  where the font has them (the Playdate's Roobert fonts do).
- `plat_draw_text` draws with the top of the line box at `y`. The core
  wraps text itself using `plat_text_width` and `plat_font_height`.
- Characters a font lacks must still advance (draw `?` or a fallback);
  questions contain Latin-1 letters such as é, ü, ñ.

## Sound

- `plat_sfx_play(id)` plays sound `id`, the file `snd/<NAME>` for
  `sound_names[id]` in `src/core/sounds.h`. Overlapping calls mix; replaying
  the same id restarts it. Silently ignore missing files.
- `plat_music_play(name, loop, start_ms)` stops any music and plays
  `mus/<name>` (for example `INTRO`, `BGLOOP2`, `1-3`, `QUESTION`)
  starting `start_ms` into the track. It returns 0 if the track cannot be
  played. `plat_music_playing()` is 1 until a non-looping track ends.
  `plat_music_position()` is the current track's position in ms (0 when
  nothing plays). The core runs the music sequence itself by polling.

## Text entry

- `plat_text_begin(initial, max_bytes)` opens the platform's own text
  entry (the Playdate system keyboard; typing on a physical keyboard)
  and returns 1, or returns 0 when there is none, in which case the core
  shows its own letter grid.
- While it is open the backend passes no buttons, pointer or crank to
  the core, and the core keeps drawing every frame.
- `plat_text_poll(buf, cap)` copies the current UTF-8 text into `buf`
  (at most `max_bytes`) and returns 0 while editing, 1 once confirmed,
  -1 once cancelled; after 1 or -1 the entry is closed.
- Desktop: printable text appends, Backspace deletes a character, Enter
  confirms, Escape cancels. Playdate: OK confirms, Cancel cancels; the
  keyboard covers the right 178 pixels, so the core draws the field in
  the left part of the screen.

## Files and saves

- `plat_file_read(path)` reads a whole read-only file from the asset
  pack (`data/items.csv`), returns a buffer the core releases with
  `plat_free`, or NULL.
- `plat_save_read` / `plat_save_write` keep small named blobs (the
  player roster) in per-user storage and must write atomically
  (temporary file then rename).
- `plat_ms()` is a monotonic millisecond clock; `plat_seed()` returns
  entropy for the random generator; `plat_log` is printf-style to a log;
  `plat_quit()` asks the backend to exit after this frame.
