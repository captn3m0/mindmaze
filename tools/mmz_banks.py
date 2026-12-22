"""Merge the question banks of several editions into one questions.csv."""
import re
import sys
from pathlib import Path

import mmz_1993
import mmz_game as game


def year(name):
    return name if len(name) == 4 else "19" + name


def load(folder):
    db, idx = folder / "MINDMAZE.DB", folder / "MINDMAZE.IDX"
    if not (db.is_file() and idx.is_file()):
        return None
    # the 1994 layout has u16 counts, so its index is not (36 u32 + pairs)
    read = mmz_1993.read_questions_1994 if folder.name == "94" else game.read_questions
    return read(db.read_bytes(), idx.read_bytes())


def merge(editions):
    """editions: {year: rows}. Identical rows are stored once; "*" marks the newest wording for All."""
    rows, newest = {}, {}
    for y in sorted(editions):
        for r in editions[y]:
            row = tuple(str(f) for f in r)
            rows.setdefault(row, {})[y] = None
            newest[tuple(re.sub(r"\W+", "", row[i].casefold()) for i in (2, 3))] = row
    latest = set(newest.values())
    return [list(row) + [" ".join(list(years) + (["*"] if row in latest else []))] for row, years in rows.items()]


def build(banks, disc_year, disc_rows):
    editions, old = {}, []
    for folder in sorted(Path(banks).iterdir()):
        if not folder.name.isdigit():
            continue
        rows = load(folder)
        if rows:
            editions[year(folder.name)] = rows
        elif (folder / "MINDMAZE.QST").is_file():
            qst, ind = (folder / "MINDMAZE.QST").read_bytes(), (folder / "MINDMAZE.IND").read_bytes()
            old = [[str(c) for c in r] + [year(folder.name), pool]
                   for r, pool in zip(mmz_1993.read_questions(qst, ind), mmz_1993.pools(ind), strict=True)]
    editions[disc_year] = disc_rows
    merged = merge(editions)
    header = game.QUESTION_HEADER + ("editions",)
    if old:
        editions["1993"] = old
        merged = [r + [""] for r in merged] + old
        header += ("pool",)
    print(f"questions: {len(merged)} rows from editions {' '.join(sorted(editions))}", file=sys.stderr)
    return game.write_csv(merged, header)
