#!/bin/sh
# usage: run.sh BIN BUILDDIR ; headless smoke run against a throwaway pack
set -e
BIN=$1; B=$2; STUB=$3
if [ -n "$STUB" ]; then
  PACK=$B/testpack-color
  SH=$B/sdl/shots
  SRC=$B/pack/color
  if [ ! -f "$PACK/img/TITLESCR.bmp" ]; then
    uv run --no-project --with pillow python -I tests/sdl/mkpack.py "$SRC/img/TITLESCR.bmp" "$PACK" x
    mkdir -p "$PACK/snd" "$PACK/mus"
    for n in RIGHT:880 WRONG:220; do
      if [ -f "$SRC/snd/${n%:*}.wav" ]; then cp "$SRC/snd/${n%:*}.wav" "$PACK/snd/"
      else ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=${n#*:}:duration=0.5" -c:a pcm_s16le "$PACK/snd/${n%:*}.wav"; fi
    done
    ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=440:duration=1.5" -ar 44100 -ac 2 -c:a pcm_s16le "$PACK/mus/INTRO.wav"
  fi
  rm -rf "$SH"
  OUT=$("$BIN" --headless --pack "$PACK" --shots "$SH" --seed 7 --shot-every 10 --script tests/sdl/smoke.script 2>&1)
  echo "$OUT"
  echo "$OUT" | grep -q "data/items.csv found" || { echo "FAIL: items.csv"; exit 1; }
  echo "$OUT" | grep -q "audio: .* peak [1-9]" || { echo "FAIL: silent audio"; exit 1; }
  for f in start moved clicked; do [ -s "$SH/$f.png" ] || { echo "FAIL: shot $f"; exit 1; }; done
  [ -s "$SH/frame_00010.png" ] || { echo "FAIL: shot-every"; exit 1; }
fi
if [ -z "$STUB" ]; then
  for m in color mono; do
    [ -f "$B/pack/$m/data/items.csv" ] || { echo "skip real $m flow: no pack"; continue; }
    F=; [ $m = mono ] && F=--mono
    D=$B/sdl/flow-$m
    rm -rf "$D"
    "$BIN" --headless $F --pack "$B/pack/$m" --shots "$D" --seed 1 --script tests/sdl/flow.script 2>&1 | tail -2
    for f in title room panel question; do [ -s "$D/$f.png" ] || { echo "FAIL: $m flow shot $f"; exit 1; }; done
    cmp -s "$D/room.png" "$D/question.png" && { echo "FAIL: $m room == question"; exit 1; }
    cmp -s "$D/title.png" "$D/room.png" && { echo "FAIL: $m title == room"; exit 1; }
  done
fi
echo "test-sdl ok"
