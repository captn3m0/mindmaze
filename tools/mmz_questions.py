#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["kaitaistruct>=0.11"]
# ///
"""Read the question bank of any edition, 1993 to 2005, with the Kaitai parsers in tools/ksy."""
import csv
import html
import io
import re
import sys
from pathlib import Path

from kaitaistruct import BytesIO, KaitaiStream

sys.path[:0] = [str(Path(__file__).resolve().parent / "ksy")]
from mindmaze_1993_ind import Mindmaze1993Ind  # noqa: E402
from mindmaze_1993_qst import Mindmaze1993Qst  # noqa: E402
from mindmaze_db import MindmazeDb  # noqa: E402
from mindmaze_idx import MindmazeIdx  # noqa: E402

CATEGORIES = ("Physical Science and Technology", "Life Science", "Geography", "History", "Social Science",
              "Religion and Philosophy", "Art, Language, and Literature", "Performing Arts",
              "Sports, Hobbies, and Pets")
ENTITIES = {"cbreve": "\u010d", "sbreve": "\u0161", "zbreve": "\u017e", "obreve": "\u014f", "Hcedil": "\u1e28"}
HEADER = ("category", "level", "question", "answer", "wrong1", "wrong2", "wrong3")


def year(name):
    return name if len(name) == 4 else "19" + name


def plain(s):
    for name, char in ENTITIES.items():
        s = s.replace("&%s;" % name, char)
    s = re.sub(r"</?(?:sub|sup|i|it|sc|scp|scap|date|dyear)/?>", "", s)
    return html.unescape(s).replace("\xa0", " ").strip()


def read(db, idx, edition):
    """Rows of a MINDMAZE.DB and .IDX, in index order. edition: the year, 1994 to 2005."""
    questions = MindmazeDb(int(edition), KaitaiStream(BytesIO(db))).questions
    rows = []
    for bucket in MindmazeIdx(int(edition), KaitaiStream(BytesIO(idx))).buckets:
        for entry in bucket.entries:
            q = questions[entry.question_id - 1]
            texts = [q.clue, q.correct_answer.text] + [a.text for a in q.wrong_answers]
            rows.append([CATEGORIES[bucket.category.value], bucket.level] + [plain(t) for t in texts])
    return rows


def read_1993(qst):
    rows = []
    for q in Mindmaze1993Qst.from_bytes(qst).questions:
        clue = plain(q.clue)
        rows.append([CATEGORIES[q.category.value - 1], q.level, clue[:1].upper() + clue[1:], plain(q.answer), "", "", ""])
    return rows


def pools_1993(ind):
    """Per record "back:size": the rows the 1993 game draws wrong answers from."""
    counts = Mindmaze1993Ind.from_bytes(ind).subtopic_counts
    return [f"{i}:{max(count, 4)}" for count in counts for i in range(count)]


def read_folder(folder):
    """Rows of the bank in a folder named after its edition, or None."""
    db, idx, qst = (folder / f"MINDMAZE.{ext}" for ext in ("DB", "IDX", "QST"))
    if db.is_file() and idx.is_file():
        return read(db.read_bytes(), idx.read_bytes(), year(folder.name))
    return read_1993(qst.read_bytes()) if qst.is_file() else None


def write_csv(rows, header=HEADER):
    f = io.StringIO()
    w = csv.writer(f, lineterminator="\r\n")
    w.writerow(header)
    w.writerows(rows)
    return f.getvalue().encode("utf-8-sig")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: mmz_questions.py FOLDER OUT.csv (FOLDER named after its edition, as 93 or 2005)")
    found = read_folder(Path(sys.argv[1]))
    if not found:
        sys.exit(f"no question bank in {sys.argv[1]}")
    Path(sys.argv[2]).write_bytes(write_csv(found))
    print(f"{len(found)} questions")
