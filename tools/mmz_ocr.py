"""OCR the story page images with tesseract and clean the text into paragraphs."""
import io
import os
import re
import subprocess
import sys
import tempfile
from shutil import which
import numpy as np
from PIL import Image
import kwaj

PAGES = ["OPEN1", "OPEN2", "END1", "END2", "END3", "END4", "END5", "END6"]
BLACKLIST = "&\u00a2\u00a3=[]_~^<>{}0123456789"
DICT = "/usr/share/cracklib/cracklib-small"
CONF = {"g": "s", "e": "s", "s": "a", "k": "s", "n": "r", "c": "o", "z": "s", "l": "I", "|": "I",
        "i": "l", "t": "l"}
FUNC = {"a", "to", "so", "as", "an", "is", "in", "of", "be", "by", "if", "at", "it", "on", "or", "we",
        "no", "my", "up", "i"}
SPECIAL = {"f": "If", "i": "If", "az": "as", "Az": "As", "m": "I'm", "emile": "smile", "cock": "cook", "Lam": "I am"}
BOLD_RUN = 1.9
ENDERS = (".", "!", "?", ":", "\u201d", '"', "\u2026")


def _tess(src, *extra):
    r = subprocess.run(["tesseract", src, "-", "--psm", "6", "-c", "tessedit_char_blacklist=" + BLACKLIST,
                        *extra], capture_output=True)
    return r.stdout.decode("utf-8", "replace")


def _bold_lines(tsv, grey):
    rows = [r.split("\t") for r in tsv.splitlines()[1:]]
    lines = {}
    for r in rows:
        if len(r) > 11 and r[0] == "5" and r[11].strip():
            lines.setdefault(tuple(int(v) for v in r[2:5]), []).append([int(v) for v in r[6:10]])
    flags = []
    for k in sorted(lines):
        bx = lines[k]
        x0, x1 = min(b[0] for b in bx) // 4, max(b[0] + b[2] for b in bx) // 4
        y0, y1 = min(b[1] for b in bx) // 4, max(b[1] + b[3] for b in bx) // 4
        sub = grey[y0:y1 + 1, x0:x1 + 1] < 128
        runs = []
        for row in sub:
            d = np.diff(np.concatenate([[0], row.astype(np.int8), [0]]))
            runs += list(np.where(d == -1)[0] - np.where(d == 1)[0])
        flags.append(bool(runs) and float(np.mean(runs)) >= BOLD_RUN)
    return flags


def ocr_page(blob):
    im = Image.open(io.BytesIO(kwaj.decompress(blob))).convert("L")
    grey = np.asarray(im)
    im = im.resize((im.width * 4, im.height * 4), Image.LANCZOS)
    with tempfile.TemporaryDirectory() as td:
        src = os.path.join(td, "p.png")
        im.save(src)
        text, tsv = _tess(src), _tess(src, "tsv")
    flags = _bold_lines(tsv, grey)
    if len(flags) != len([x for x in text.splitlines() if x.strip()]):
        print("warning: OCR line count mismatch, bold detection skipped", file=sys.stderr)
        flags = []
    return text, flags


def clean(raw, flags=()):
    raw = raw.replace("[", "(").replace("]", ")").replace("|", "I")
    raw = re.sub(r"\bl\b", "I", raw)
    raw = re.sub(r"\b[lL](?=(am|will|would|have|had|could|can|know|want)\b)", "I ", raw)
    raw = re.sub(r"Mind\s?[hHmM]\s?aze", "MindMaze", raw)
    raw = re.sub(r"(?<![\w])([\"\u201c])[\"\u201c]", r"\1", raw)
    raw = re.sub(r"(?<=[.,!?]) {2,}(?=[a-z])", " I ", raw)
    raw = repair(raw)
    flags, k = list(flags), 0
    paras, cur, cf = [], [], []
    for line in raw.splitlines() + [""]:
        line = line.strip()
        if line:
            cur.append(line)
            cf.append(k < len(flags) and flags[k])
            k += 1
            continue
        if not cur:
            continue
        if cur[-1].endswith(ENDERS):
            paras.append(("\x01" if sum(cf) * 2 > len(cf) else "") + _join(cur))
            cur, cf = [], []
        else:
            cur.append("")
    return "\n\n".join(p for p in paras if p.strip("\x01"))


class Words:
    def __init__(self):
        self.tess, self.crack = set(), set()
        if os.path.exists(DICT):
            with open(DICT, errors="ignore") as f:
                self.crack = {w.strip().lower() for w in f}
        self._tess()

    def _tess(self):
        if not (which("combine_tessdata") and which("dawg2wordlist")):
            return
        r = subprocess.run(["tesseract", "--list-langs"], capture_output=True, text=True)
        m = re.search(r'directory[^"]*"([^"]+)"', r.stdout + r.stderr) or re.search(r'in "([^"]+)"', r.stdout + r.stderr)
        td = os.environ.get("TESSDATA_PREFIX") or (m[1] if m else "/usr/share/tessdata")
        src = os.path.join(td, "eng.traineddata")
        if not os.path.exists(src):
            return
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(["combine_tessdata", "-u", src, os.path.join(d, "eng")], capture_output=True)
            out = os.path.join(d, "w.txt")
            subprocess.run(["dawg2wordlist", os.path.join(d, "eng.lstm-unicharset"),
                            os.path.join(d, "eng.lstm-word-dawg"), out], capture_output=True)
            if os.path.exists(out):
                with open(out, errors="ignore") as f:
                    self.tess = {w.strip().lower() for w in f}

    def __bool__(self):
        return bool(self.tess or self.crack)

    def __contains__(self, w):
        if self.tess and self.crack:
            if w not in self.tess:
                return False
            if w in self.crack:
                return True
            return len(w) >= 6 and not any(w[:i] in FUNC and len(w) - i >= 3 and w[i:] in self.tess
                                           for i in range(1, 3))
        return w in (self.tess or self.crack)


def _ok(w, words):
    c = re.sub(r"[^A-Za-z']", "", w).lower().split("'")[0]
    return c == "" or c in words or (len(c) <= 1 and c in "ai")


def _fix(core, words):
    low = core.lower()
    alts = []
    for i, ch in enumerate(low):
        alts += [low[:i] + r + low[i + 1:] for r in CONF.get(ch, "").lower()]
    alts += [low[:i] + low[i + 1:] for i, ch in enumerate(low) if ch == "w"]
    for w in alts:
        if w in words:
            return w
    return None


def _split(core, words):
    low = core.lower()
    best = None
    for i in range(1, len(low)):
        a, b = low[:i], low[i:]
        if all(x in words and (len(x) > 1 or x in "ai") for x in (a, b)):
            score = (a in FUNC and len(b) >= 3, min(len(a), len(b)))
            if best is None or score > best[0]:
                best = (score, a, b)
    return best and (best[1], best[2])


def repair(text):
    words = Words()
    if not words:
        return text
    lines = []
    for line in text.split("\n"):
        toks = line.split(" ")
        out, i = [], 0
        while i < len(toks):
            t = toks[i]
            m = re.match(r"^([^A-Za-z]*)([A-Za-z']+)([^A-Za-z]*)$", t)
            if "MindMaze" in t:
                out.append(t)
                i += 1
                continue
            if m and m[2] in SPECIAL:
                out.append(m[1] + SPECIAL[m[2]] + m[3])
                i += 1
                continue
            if m and i + 1 < len(toks) and _ok(m[2], words):
                nm = re.match(r"^([A-Za-z]+)([^A-Za-z]*)$", toks[i + 1])
                if nm and len(nm[1]) <= 4 and not _ok(nm[1], words) and (m[2] + nm[1]).lower() in words:
                    out.append(m[1] + m[2] + nm[1] + nm[2])
                    i += 2
                    continue
            if not m or _ok(m[2], words):
                out.append(t)
                i += 1
                continue
            pre, core, post = m.groups()
            low = core.lower()
            res = None
            if i + 1 < len(toks):
                nxt = re.sub(r"[^A-Za-z]", "", toks[i + 1]).lower()
                cand = low + nxt if nxt else None
                if cand and (cand in words or _fix(cand, words)):
                    res, post = cand if cand in words else _fix(cand, words), re.match(r"^.*?([^A-Za-z]*)$", toks[i + 1])[1]
                    i += 1
            if res is None:
                res = _fix(core, words)
            if res is None:
                sp = _split(core, words)
                res = sp and sp[0] + " " + sp[1]
            if res is None:
                out.append(t)
                i += 1
                continue
            if core[0].isupper():
                res = res[0].upper() + res[1:]
            out.append(pre + res + post)
            i += 1
        lines.append(" ".join(out))
    return "\n".join(lines)


def _join(lines):
    out = ""
    for ln in [x for x in lines if x]:
        if out.endswith("-") and ln[:1].islower():
            out = out[:-1] + ln
        else:
            out = (out + " " + ln) if out else ln
    return out


def build(bag, verbose=False):
    if not which("tesseract"):
        print("warning: tesseract not found, story page text left empty", file=sys.stderr)
        return {}
    res = {}
    for n in PAGES:
        res[n] = clean(*ocr_page(bag.read(n + ".DI$")))
        if verbose:
            print(f"--- {n}\n{res[n].replace(chr(1), '[bold] ')}", file=sys.stderr)
    return res
