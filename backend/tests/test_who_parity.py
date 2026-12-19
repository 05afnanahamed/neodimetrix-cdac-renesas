"""Parity with WHO's own algorithm.
An independent Python port of WHO's R package `anthro` (z-score-helper.R, z-score-weight-for-lenhei.R,
z-score-weight-for-age.R, z-score-length-for-age.R) is run on the RAW official data files in data/who/official/
and compared with the server's implementation for thousands of random children."""
import math
import random
from pathlib import Path

import pytest
from app.clinical import who
from app.db import SessionLocal

RAW = Path(__file__).resolve().parent.parent / "data" / "who" / "official"


def _load(name, xcol):
    lines = (RAW / f"{name}.txt").read_text().splitlines()
    head = lines[0].split("\t")
    d = {}
    for l in lines[1:]:
        r = dict(zip(head, l.split("\t")))
        d[(int(r["sex"]), round(float(r[xcol]), 1) if xcol != "age" else int(r[xcol]))] = (float(r["l"]), float(r["m"]), float(r["s"]))
    return d


WFL, WFH = _load("wflanthro", "length"), _load("wfhanthro", "height")
WEI, LEN = _load("weianthro", "age"), _load("lenanthro", "age")
BMI = _load("bmianthro", "age")


def _z(y, l, m, s):                                   # compute_zscore
    return ((y / m) ** l - 1) / (s * l)


def _z_adj(y, l, m, s):                               # compute_zscore_adjusted
    sd = lambda k: m * (1 + l * s * k) ** (1 / l)
    z = _z(y, l, m, s)
    if z > 3:
        return 3 + (y - sd(3)) / (sd(3) - sd(2))
    if z < -3:
        return -3 + (y - sd(-3)) / (sd(-2) - sd(-3))
    return z


def who_wflh(sex, weight_kg, lenhei_cm, unit, age_days):
    """anthro: adjust_lenhei, then join_on_l (age < 731) / join_on_h (>= 731), interpolating L, M, S between 0.1 cm rows."""
    if unit == "h" and age_days < 731:
        lenhei_cm += 0.7
    if unit == "l" and age_days >= 731:
        lenhei_cm -= 0.7
    table, lo, hi = (WFL, 45, 110) if age_days < 731 else (WFH, 65, 120)
    if not (lo <= lenhei_cm <= hi):
        return None
    low = math.floor(lenhei_cm * 10 + 1e-9) / 10
    diff = (lenhei_cm - low) / 0.1
    a = table[(sex, round(low, 1))]
    if diff > 1e-6:
        b = table[(sex, round(low + 0.1, 1))]
        a = tuple(a[i] + diff * (b[i] - a[i]) for i in range(3))
    return _z_adj(weight_kg, *a)


def who_wfa(sex, weight_kg, age_days):
    r = WEI.get((sex, age_days))
    return None if r is None else _z_adj(weight_kg, *r)


def who_lfa(sex, lenhei_cm, unit, age_days):
    if unit == "h" and age_days < 731:
        lenhei_cm += 0.7
    if unit == "l" and age_days >= 731:
        lenhei_cm -= 0.7
    r = LEN.get((sex, age_days))
    return None if r is None else _z(lenhei_cm, *r)


def who_bfa(sex, weight_kg, lenhei_cm, unit, age_days):
    """anthro: cbmi = weight / (adjusted length in m)^2, then the adjusted (tail-corrected) z-score on bmianthro."""
    if unit == "h" and age_days < 731:
        lenhei_cm += 0.7
    if unit == "l" and age_days >= 731:
        lenhei_cm -= 0.7
    r = BMI.get((sex, age_days))
    return None if r is None else _z_adj(weight_kg / ((lenhei_cm / 100) ** 2), *r)


@pytest.fixture(scope="module")
def session():
    with SessionLocal() as s:
        who.tables.load(s)
        yield s


def _cases(n, seed):
    rnd = random.Random(seed)
    for _ in range(n):
        sex, age = rnd.choice((1, 2)), rnd.randint(0, 1826)
        mode = rnd.choice((0, 1))
        base = who.tables.get("lhfa", sex, age)
        from app.clinical.lms import y_for_z
        length_mm = round(y_for_z(*base, rnd.uniform(-3.5, 3.5)) * 10)
        yield sex, age, mode, length_mm, rnd.uniform(-5.5, 5.5)


def test_weight_for_length_height_matches_who(session):
    from app.clinical.lms import y_for_z
    bad = exact = n = 0
    for sex, age, mode, length_mm, zt in _cases(6000, 1):
        ind, x = who._table_and_length(length_mm, mode, age)
        row = who.tables.get(ind, sex, x)
        if row is None:
            continue
        weight_g = round(y_for_z(*row, zt) * 1000)
        mine = who.compute_wfl(session, sex, length_mm, weight_g, mode, age)
        theirs = who_wflh(sex, weight_g / 1000, length_mm / 10, "h" if mode else "l", age)
        assert theirs is not None and mine.z is not None, (sex, age, mode, length_mm)
        n += 1
        d = abs(round(mine.z, 2) - round(theirs, 2))
        exact += d < 1e-9
        bad += d > 0.011
    assert n > 4000 and bad == 0 and exact / n > 0.995, (n, bad, exact)


def test_out_of_range_agrees_with_who(session):
    for sex, age, mode, length_mm, _ in _cases(2000, 7):
        length_mm += random.Random(length_mm).choice((-300, 0, 400))           # push some outside the tables
        mine = who.compute_wfl(session, sex, length_mm, 9000, mode, age)
        theirs = who_wflh(sex, 9.0, length_mm / 10, "h" if mode else "l", age)
        assert (mine.z is None) == (theirs is None), (sex, age, mode, length_mm)


def test_weight_for_age_matches_who(session):
    rnd = random.Random(3)
    bad = n = 0
    for sex, age, *_ in _cases(5000, 2):
        row = WEI[(sex, age)]
        from app.clinical.lms import y_for_z
        w = round(y_for_z(*row, rnd.uniform(-6, 5.5)) * 1000)
        mine, theirs = who.compute_wfa(session, sex, w, age), who_wfa(sex, w / 1000, age)
        n += 1
        bad += abs(round(mine, 2) - round(theirs, 2)) > 0.011
    assert bad == 0 and n == 5000


def test_length_for_age_matches_who_including_lying_standing_switch(session):
    bad = n = 0
    for sex, age, mode, length_mm, _ in _cases(6000, 4):
        mine, theirs = who.compute_lhfa(session, sex, length_mm, mode, age), who_lfa(sex, length_mm / 10, "h" if mode else "l", age)
        n += 1
        bad += abs(round(mine, 2) - round(theirs, 2)) > 0.011
    assert bad == 0
    for age in (729, 730, 731, 732):                                           # the day WHO switches between recumbent and standing tables
        for mode in (0, 1):
            m, t = who.compute_lhfa(session, 1, 850, mode, age), who_lfa(1, 85.0, "h" if mode else "l", age)
            assert abs(round(m, 2) - round(t, 2)) < 0.011, (age, mode)


def test_classification_uses_the_rounded_z():
    assert who.status_from_z(-3.004) == "normal" or who.status_from_z(-3.004) == "mam"   # rounds to -3.00: not below -3 -> MAM, as WHO reports it
    assert who.status_from_z(-3.004) == "mam"
    assert who.status_from_z(-3.006) == "sam" and who.status_from_z(-2.0) == "normal" and who.status_from_z(-2.004) == "normal" and who.status_from_z(-2.006) == "mam"
