"""Converts the OFFICIAL WHO Anthro data files in data/who/official/ (tab separated: sex, x, L, M, S) into the per-sex CSVs
the importer reads.  Source: WHO's own R package, https://github.com/worldhealthorganization/anthro (data-raw/growthstandards).
  python -m scripts.convert_who_anthro
Output header names tell the importer the unit: Height/Length = cm (x10 -> mm), Day = days."""
import csv
from pathlib import Path

D = Path(__file__).resolve().parent.parent / "data" / "who"
SRC = D / "official"
# (file, x column, output prefix, header name)
JOBS = [("wfhanthro", "height", "wfh", "Height"), ("weianthro", "age", "wfa", "Day"), ("lenanthro", "age", "lhfa", "Day"),
        ("bmianthro", "age", "bfa", "Day")]


def main():
    for fn, xcol, prefix, xname in JOBS:
        lines = (SRC / f"{fn}.txt").read_text().splitlines()
        head = lines[0].split("\t")
        rows = [dict(zip(head, l.split("\t"))) for l in lines[1:] if l.strip()]
        for sex, sn in ((1, "boys"), (2, "girls")):
            sel = [r for r in rows if int(r["sex"]) == sex]
            with open(D / f"{prefix}_{sn}.csv", "w", newline="") as f:
                w = csv.writer(f)
                w.writerow([xname, "L", "M", "S"])
                for r in sel:
                    w.writerow([r[xcol], r["l"], r["m"], r["s"]])
            print(f"wrote {prefix}_{sn}.csv ({len(sel)} rows)")


if __name__ == "__main__":
    main()
