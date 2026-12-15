# WHO data provenance
- `wfl_boys.xlsx`, `wfl_girls.xlsx`: WHO "expanded" weight-for-length tables (0.1 cm steps), taken from the project's firmware repo.
- `wfh_*.csv`, `wfa_*.csv`, `lhfa_*.csv`: converted from the third-party `pygrowup` JSON mirror of the WHO tables
  (monthly age steps, 0.5 cm height steps). The mirror's weight-for-length rows are IDENTICAL to the official files
  (131 rows x 2 sexes, max |diff| = 0), which supports its fidelity, but these tables are NOT verified against WHO.
- Age is stored in days as month x 30.4375 and interpolated linearly (WHO Anthro uses daily values: small differences possible).
**TODO before clinical use: replace with the official WHO files and re-run `python -m scripts.import_who --auto`.**
