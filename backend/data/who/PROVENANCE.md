# WHO data provenance
All eight tables (weight-for-length, weight-for-height, weight-for-age, length/height-for-age, boys and girls) are the **official WHO Child Growth Standards LMS data**, taken from WHO's own R package `anthro`
(https://github.com/worldhealthorganization/anthro, folder `data-raw/growthstandards`; the package code is GPL-3, the growth-standard data are WHO's).
- `official/*.txt`: the four source files exactly as published (only line endings normalised): `wflanthro` (0.1 cm rows, 45-110 cm), `wfhanthro` (0.1 cm rows, 65-120 cm), `weianthro` (daily, 0-1826 days), `lenanthro` (daily, 0-1826 days; recumbent length up to day 730, standing height from day 731).
- `wfh_*.csv`, `wfa_*.csv`, `lhfa_*.csv`: converted from those files by `scripts/convert_who_anthro.py`.
- `wfl_boys.xlsx`, `wfl_girls.xlsx`: the WHO "expanded" weight-for-length tables from the project's firmware repository. They were checked against `wflanthro`: 651 rows per sex, maximum difference in L, M and S = 0.
Verification done in the test suite (`tests/test_who_parity.py`): the server's z-scores equal an independent port of WHO's own algorithm (`anthro/R/z-score-*.R`) computed straight from the raw official files, for thousands of random children.
**Still recommended:** compare a few rows with the tables on the WHO website (https://www.who.int/tools/child-growth-standards/standards) because these files were obtained from the GitHub copy of WHO's package, not from who.int directly (who.int is not reachable from the build environment).
