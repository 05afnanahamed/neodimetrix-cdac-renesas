# WHO data: current state

**Loaded (all ten tables, boys and girls):** weight-for-length 45-110 cm, weight-for-height 65-120 cm, weight-for-age 0-1826 days, length/height-for-age 0-1826 days, BMI-for-age (BAZ) 0-1826 days (daily rows).

**Source:** the official WHO Child Growth Standards data as shipped in WHO's own R package `anthro` (https://github.com/worldhealthorganization/anthro). The project's own weight-for-length files (from the firmware repository) were checked against it: identical (651 rows per sex, difference 0).
Details: `backend/data/who/PROVENANCE.md`.

**What was verified (automatically, in `tests/test_who_parity.py`):**
- the server's z-scores equal an independent port of WHO's algorithm run on the raw official files: weight-for-length/height, weight-for-age, length/height-for-age, BMI-for-age (BMI computed from the 0.7 cm-adjusted length, same tail adjustment as weight-for-age), including the +/-3 SD tail adjustment, the 0.7 cm lying/standing correction, the switch at 731 days, and out-of-range behaviour;
- deliberately breaking the code (wrong age cut-off, wrong tail formula, 0.8 cm instead of 0.7 cm) makes those tests fail, so they are not vacuous.

**Rules copied from WHO's code (so the numbers match WHO Anthro):** age < 731 days uses weight-for-length, from 731 days weight-for-height; a standing measurement under 731 days gets +0.7 cm, a lying one from 731 days gets -0.7 cm; z-scores are rounded to 2 decimals before SAM/MAM classification; WHO's "implausible value" limits (weight-for-length |z| > 5, weight-for-age < -6 or > 5, length-for-age |z| > 6) and standing height under 9 months are flagged in the portal as plausibility warnings.

**Still recommended before any real use:** compare a few rows with the tables on the WHO website (who.int), because the files were obtained from the GitHub copy of WHO's package (who.int is not reachable from the build environment); and have a clinician review the SAM/MAM thresholds and the trend thresholds (the latter are our own and are labelled "needs clinical validation").
To use files downloaded from who.int instead: save them in `backend/data/who/` as `wfh_boys.xlsx`, `wfh_girls.xlsx`, `wfa_boys.xlsx`, ... (first column = Day, Month, Length or Height; the importer detects the unit from the header and an `.xlsx` overrides the `.csv`), then run `python -m scripts.import_who --auto`.
