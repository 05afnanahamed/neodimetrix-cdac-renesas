# WHO data: current state and what is still worth doing

**Loaded today (all 8 tables, both sexes):** weight-for-length 45-110 cm, weight-for-height 65-120 cm, weight-for-age 0-60 months, length/height-for-age 0-60 months.

**Provenance (see `backend/data/who/PROVENANCE.md`):**
- Weight-for-length: the official WHO "expanded" `.xlsx` files from the project's firmware repo.
- The other three: converted from the third-party `pygrowup` mirror of the WHO tables. Its weight-for-length rows are identical to the official files (131 rows x 2 sexes, zero difference), which supports its fidelity, but these three are **not verified against WHO**. Age tables are monthly and interpolated linearly in days.

**Recommended before any real use:** download the official files from the WHO Child Growth Standards site (weight-for-height, weight-for-age, length/height-for-age, "expanded tables"), save them in `backend/data/who/` as `wfh_boys.xlsx`, `wfh_girls.xlsx`, `wfa_boys.xlsx`, `wfa_girls.xlsx`, `lhfa_boys.xlsx`, `lhfa_girls.xlsx` (header row must contain L, M, S, first column = height in cm or age in days; for age tables in days pass `--x-scale 1` to the manual import), then run `python -m scripts.import_who --auto`. The `.xlsx` files take precedence over the `.csv` mirror files only if you delete or rename the `.csv` ones.
Also verify the +/-3 SD tail adjustment in `backend/app/clinical/lms.py` against the WHO technical documentation.
