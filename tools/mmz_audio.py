"""Audio helpers: MIDI filtering, exact duration, ffmpeg and fluidsynth wrappers."""
import os
import struct
import subprocess
import tempfile
import wave
import numpy as np

MUSIC = ["INTRO", "BGLOOP1", "BGLOOP2", "BGLOOP3", "1-2", "1-3", "2-1", "2-3",
         "3-1", "3-2", "QUESTION", "ATRIUM", "FINALET", "G-FINAL"]


def _vlq(d, o):
    v = 0
    while True:
        b = d[o]
        o += 1
        v = (v << 7) | (b & 0x7F)
        if not b & 0x80:
            return v, o


def _enc_vlq(v):
    out = [v & 0x7F]
    v >>= 7
    while v:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    return bytes(reversed(out))


def parse_midi(d):
    if d[:4] != b"MThd":
        raise ValueError("not a MIDI file")
    fmt, ntr, div = struct.unpack_from(">HHH", d, 8)
    o = 8 + struct.unpack_from(">I", d, 4)[0]
    tracks = []
    for _ in range(ntr):
        if d[o:o + 4] != b"MTrk":
            raise ValueError("bad MIDI track")
        ln = struct.unpack_from(">I", d, o + 4)[0]
        tracks.append(_events(d[o + 8:o + 8 + ln]))
        o += 8 + ln
    return fmt, div, tracks


def _events(t):
    ev, o, status, tick = [], 0, 0, 0
    while o < len(t):
        dt, o = _vlq(t, o)
        tick += dt
        b = t[o]
        if b == 0xFF:
            typ = t[o + 1]
            ln, p = _vlq(t, o + 2)
            ev.append((tick, None, bytes([0xFF, typ]) + _enc_vlq(ln) + t[p:p + ln]))
            o = p + ln
        elif b in (0xF0, 0xF7):
            ln, p = _vlq(t, o + 1)
            ev.append((tick, None, bytes([b]) + _enc_vlq(ln) + t[p:p + ln]))
            o = p + ln
        else:
            if b & 0x80:
                status = b
                o += 1
            n = 1 if status >> 4 in (0xC, 0xD) else 2
            ev.append((tick, status & 0x0F, bytes([status]) + t[o:o + n]))
            o += n
    return ev


def filter_midi(d):
    fmt, div, tracks = parse_midi(d)
    out = [b"MThd", struct.pack(">IHHH", 6, fmt, len(tracks), div)]
    for tr in tracks:
        body, last = bytearray(), 0
        for tick, ch, raw in tr:
            if ch is not None and ch >= 10:
                continue
            body += _enc_vlq(tick - last) + raw
            last = tick
        out += [b"MTrk", struct.pack(">I", len(body)), bytes(body)]
    return b"".join(out)


def duration(d):
    _fmt, div, tracks = parse_midi(d)
    tempi = sorted({(t, int.from_bytes(r[3:6], "big")) for tr in tracks for t, c, r in tr
                    if c is None and r[:2] == b"\xff\x51"})
    end = max(t for tr in tracks for t, _c, _r in tr)
    secs, last, tempo = 0.0, 0, 500000
    for t, tp in tempi:
        if t >= end:
            break
        secs += (t - last) * tempo / div / 1e6
        last, tempo = t, tp
    return secs + (end - last) * tempo / div / 1e6


def need(tool):
    from shutil import which
    if not which(tool):
        raise SystemExit(f"error: required tool '{tool}' not found in PATH")


def ffmpeg(args, data=None):
    r = subprocess.run(["ffmpeg", "-v", "error", "-y"] + args, input=data, capture_output=True)
    if r.returncode:
        raise RuntimeError("ffmpeg failed: " + r.stderr.decode(errors="replace"))
    return r.stdout


def encode_sound(wav_bytes, ima):
    with tempfile.TemporaryDirectory() as td:
        src, dst = os.path.join(td, "i.wav"), os.path.join(td, "o.wav")
        open(src, "wb").write(wav_bytes)
        if ima:
            ffmpeg(["-i", src, "-ac", "1", "-ar", "22050", "-c:a", "adpcm_ima_wav", dst])
        else:
            ffmpeg(["-i", src, "-c:a", "pcm_s16le", dst])
        return open(dst, "rb").read()


def render_music(mid, soundfont, mono, stereo_ima=False):
    secs = duration(mid)
    rate = 44100
    with tempfile.TemporaryDirectory() as td:
        m, raw, dst = (os.path.join(td, n) for n in ("i.mid", "r.wav", "o.wav"))
        open(m, "wb").write(mid)
        r = subprocess.run(["fluidsynth", "-ni", "-q", "-r", str(rate), "-F", raw, soundfont, m],
                           capture_output=True, stdin=subprocess.DEVNULL)
        if r.returncode or not os.path.exists(raw):
            raise RuntimeError("fluidsynth failed: " + r.stderr.decode(errors="replace"))
        with wave.open(raw) as w:
            ch, frames = w.getnchannels(), w.readframes(w.getnframes())
        a = np.frombuffer(frames, "<i2").reshape(-1, ch).astype(np.float32)
        n = int(round(secs * rate))
        a = a[:n] if len(a) >= n else np.pad(a, ((0, n - len(a)), (0, 0)))
        peak = float(np.abs(a).max())
        if peak > 0:
            a *= (10 ** (-1 / 20) * 32768) / peak
        a = np.clip(a, -32768, 32767).astype("<i2")
        clean = os.path.join(td, "c.wav")
        with wave.open(clean, "wb") as w:
            w.setnchannels(ch)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(a.tobytes())
        if mono or stereo_ima:
            chans = "2" if stereo_ima else "1"
            ffmpeg(["-i", clean, "-ac", chans, "-ar", "22050", "-c:a", "adpcm_ima_wav", dst])
        else:
            ffmpeg(["-i", clean, "-ac", "2", "-c:a", "pcm_s16le", dst])
        return open(dst, "rb").read(), secs
