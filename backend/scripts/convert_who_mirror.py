"""Converts the pygrowup JSON mirror of the WHO tables (https://github.com/ewheeler/pygrowup) into
data/who/*.csv with columns x,L,M,S. NOT needed at runtime; kept for transparency.
  python -m scripts.convert_who_mirror path\\to\\pygrowup\\pygrowup\\tables
Provenance: third-party mirror. Its weight-for-length rows were verified IDENTICAL to the official WHO
expanded xlsx (131 rows x 2 sexes, max |diff| of L, M, S = 0). Other tables are NOT independently verified."""
import csv, json, sys
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "data" / "who"


def rows(p, key):
    return [(float(r[key]), float(r["L"]), float(r["M"]), float(r["S"])) for r in json.load(open(p))]


def write(name, data):
    with open(OUT / name, "w", newline="") as f:
        w = csv.writer(f); w.writerow(["x", "L", "M", "S"]); w.writerows(data)
    print("wrote", name, len(data), "rows")


def main(src):
    T = Path(src)
    for sx in ("boys", "girls"):
        write(f"wfh_{sx}.csv", rows(T / f"wfh_{sx}_2_5_zscores.json", "Height"))
        write(f"wfa_{sx}.csv", rows(T / f"wfa_{sx}_0_5_zscores.json", "Month"))
        lo = [r for r in rows(T / f"lhfa_{sx}_0_2_zscores.json", "Month") if r[0] < 24]   # recumbent length 0-23 mo
        hi = rows(T / f"lhfa_{sx}_2_5_zscores.json", "Month")                            # standing height 24-60 mo
        write(f"lhfa_{sx}.csv", lo + hi)


if __name__ == "__main__":
    main(sys.argv[1])
