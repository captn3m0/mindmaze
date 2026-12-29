"""Merge the question banks of several editions into one questions.csv."""
import re
import sys
from pathlib import Path

import mmz_questions as questions
from mmz_questions import year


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
        rows = questions.read_folder(folder)
        if rows and year(folder.name) == "1993":
            pools = questions.pools_1993((folder / "MINDMAZE.IND").read_bytes())
            old = [[str(c) for c in r] + ["1993", pool] for r, pool in zip(rows, pools, strict=True)]
        elif rows:
            editions[year(folder.name)] = rows
    editions[disc_year] = disc_rows
    merged = merge(editions)
    header = questions.HEADER + ("editions",)
    if old:
        editions["1993"] = old
        merged = [r + [""] for r in merged] + old
        header += ("pool",)
    print(f"questions: {len(merged)} rows from editions {' '.join(sorted(editions))}", file=sys.stderr)
    return questions.write_csv(merged, header)
