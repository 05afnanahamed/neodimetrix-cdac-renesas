"""Import official WHO LMS tables (xlsx/csv) into who_lms.
  python -m scripts.import_who --auto
  python -m scripts.import_who --indicator wfh --sex 1 --file path\\wfh_boys.xlsx --x-scale 10
x-scale: 10 converts cm -> mm (length/height tables); 30.4375 converts months -> days.
Expected columns (header names, case-insensitive): first column = x, then L, M, S."""
import argparse, csv
from pathlib import Path
from sqlalchemy import delete
from app.db import Base, SessionLocal, engine
from app.models import WhoLms

DATA = Path(__file__).resolve().parent.parent / "data" / "who"
AUTO = [("wfl", 1, "wfl_boys.xlsx", 10), ("wfl", 2, "wfl_girls.xlsx", 10),
        ("wfh", 1, "wfh_boys.csv", 10), ("wfh", 2, "wfh_girls.csv", 10),
        ("wfa", 1, "wfa_boys.csv", 30.4375), ("wfa", 2, "wfa_girls.csv", 30.4375),
        ("lhfa", 1, "lhfa_boys.csv", 30.4375), ("lhfa", 2, "lhfa_girls.csv", 30.4375),
        ("bfa", 1, "bfa_boys.csv", 30.4375), ("bfa", 2, "bfa_girls.csv", 30.4375)]
# For each entry the importer also accepts the other extension (.xlsx <-> .csv) if the listed file is absent.


def read_rows(path: Path):
    if path.suffix.lower() in (".xlsx", ".xlsm"):
        import openpyxl
        ws = openpyxl.load_workbook(path, data_only=True).worksheets[0]
        return [list(r) for r in ws.iter_rows(values_only=True)]
    with open(path, newline="") as f:
        return [r for r in csv.reader(f, delimiter="\t" if path.suffix == ".txt" else ",")]


def import_file(session, indicator, sex, path: Path, x_scale):
    rows = read_rows(path)
    hdr = [str(c).strip().lower().lstrip("\ufeff") if c is not None else "" for c in rows[0]]
    try:
        iL, iM, iS = hdr.index("l"), hdr.index("m"), hdr.index("s")
    except ValueError:
        raise SystemExit(f"{path.name}: header must contain L, M, S; got {hdr}")
    first = hdr[0]
    if first.startswith(("length", "height")):
        x_scale = 10          # cm -> mm
    elif first.startswith("month"):
        x_scale = 30.4375     # months -> days
    elif first.startswith("day"):
        x_scale = 1           # already days
    # (header "x": keep the scale passed in)
    session.execute(delete(WhoLms).where(WhoLms.indicator == indicator, WhoLms.sex == sex))
    n = 0
    for r in rows[1:]:
        try:
            x = round(float(r[0]) * x_scale)
            session.add(WhoLms(indicator=indicator, sex=sex, x=int(x), L=float(r[iL]), M=float(r[iM]),
                               S=float(r[iS]), source_file=path.name))
            n += 1
        except (TypeError, ValueError):
            continue
    session.commit()
    return n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--auto", action="store_true")
    ap.add_argument("--indicator"); ap.add_argument("--sex", type=int); ap.add_argument("--file")
    ap.add_argument("--x-scale", type=float, default=10)
    a = ap.parse_args()
    Base.metadata.create_all(engine)  # no-op if alembic already created tables
    with SessionLocal() as s:
        if a.auto:
            for ind, sex, fn, sc in AUTO:
                base = DATA / fn
                cands = [base.with_suffix(".xlsx"), base.with_suffix(".csv")]   # an .xlsx dropped into data/who/ overrides the committed .csv
                p = next((c for c in cands if c.exists()), base)
                print(f"{ind:5s} sex={sex}", f"-> {p.name}: imported {import_file(s, ind, sex, p, sc)} rows" if p.exists() else "MISSING (upload later)")
        else:
            print("imported", import_file(s, a.indicator, a.sex, Path(a.file), a.x_scale), "rows")


if __name__ == "__main__":
    main()
