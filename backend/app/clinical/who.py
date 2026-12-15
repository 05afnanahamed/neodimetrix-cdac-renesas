from __future__ import annotations
from bisect import bisect_left
from dataclasses import dataclass
from sqlalchemy import select
from . import lms
from ..config import settings
from ..models import WhoLms

WHO_REF = "who2006-lms"
LYING_STANDING_MM = 7  # WHO: standing height is 0.7 cm less than recumbent length


class WhoTables:
    def __init__(self):
        self._xs: dict = {}
        self._rows: dict = {}
        self.loaded = False

    def load(self, session):
        self._xs, self._rows = {}, {}
        q = select(WhoLms.indicator, WhoLms.sex, WhoLms.x, WhoLms.L, WhoLms.M, WhoLms.S).order_by(
            WhoLms.indicator, WhoLms.sex, WhoLms.x)
        for ind, sex, x, L, M, S in session.execute(q):
            self._xs.setdefault((ind, sex), []).append(x)
            self._rows.setdefault((ind, sex), []).append((L, M, S))
        self.loaded = True

    def has(self, ind, sex) -> bool:
        return (ind, sex) in self._xs

    def bounds(self, ind, sex):
        xs = self._xs[(ind, sex)]
        return xs[0], xs[-1]

    def get(self, ind, sex, x):
        xs = self._xs.get((ind, sex))
        if not xs or x < xs[0] or x > xs[-1]:
            return None
        i = bisect_left(xs, x)
        if xs[i] == x:
            return self._rows[(ind, sex)][i]
        x0, x1 = xs[i - 1], xs[i]
        a, b = self._rows[(ind, sex)][i - 1], self._rows[(ind, sex)][i]
        f = (x - x0) / (x1 - x0)
        return tuple(a[k] + f * (b[k] - a[k]) for k in range(3))


tables = WhoTables()


@dataclass
class ZResult:
    z: float | None
    indicator: str | None
    note: str


def compute_wfl(session, sex: int, length_mm: int, weight_g: int, mode: int, age_months: float | None) -> ZResult:
    """Weight-for-length (<24 mo or age unknown) / weight-for-height (>=24 mo)."""
    if not tables.loaded:
        tables.load(session)
    if sex not in (1, 2):
        return ZResult(None, None, "needs_sex")
    ind, x = "wfl", length_mm
    if age_months is not None and age_months >= 24:
        ind = "wfh"
        if mode == 0:
            x -= LYING_STANDING_MM
    elif age_months is not None and mode == 1:
        x += LYING_STANDING_MM
    if not tables.has(ind, sex):
        return ZResult(None, ind, f"{ind}_table_missing")
    row = tables.get(ind, sex, x)
    if row is None:
        return ZResult(None, ind, "out_of_table")
    return ZResult(lms.z_who(weight_g / 1000.0, *row), ind, "ok")


def weight_for_z(session, sex: int, length_mm: int, z: float) -> float | None:
    if not tables.loaded:
        tables.load(session)
    row = tables.get("wfl", sex, length_mm)
    return None if row is None else lms.y_for_z(*row, z) * 1000.0


def status_from_z(z: float | None) -> str:
    if z is None:
        return "unknown"
    if z < settings.sam_z:
        return "sam"
    if z < settings.mam_z:
        return "mam"
    return "normal"


AGE_MAX_DAYS = 1857


def _age_x(age_days):
    return None if age_days is None or age_days < 0 or age_days > AGE_MAX_DAYS else int(round(age_days))


def compute_wfa(session, sex, weight_g, age_days):
    """Weight-for-age z (WHO tail adjustment applies). None if no age/sex/table."""
    if not tables.loaded:
        tables.load(session)
    x = _age_x(age_days)
    if sex not in (1, 2) or x is None:
        return None
    row = tables.get("wfa", sex, x)
    return None if row is None else lms.z_who(weight_g / 1000.0, *row)


def compute_lhfa(session, sex, length_mm, mode, age_days):
    """Length/height-for-age z (no tail adjustment for height indicators)."""
    if not tables.loaded:
        tables.load(session)
    x = _age_x(age_days)
    if sex not in (1, 2) or x is None:
        return None
    mm = length_mm
    if age_days < 730 and mode == 1:
        mm += LYING_STANDING_MM
    elif age_days >= 730 and mode == 0:
        mm -= LYING_STANDING_MM
    row = tables.get("lhfa", sex, x)
    return None if row is None else lms.z_raw(mm / 10.0, *row)


def curves(session, indicator, sex, max_points=70):
    """SD curves (-3..+3) for charts. x in cm (wfl/wfh) or months (wfa/lhfa); y in kg or cm."""
    if not tables.loaded:
        tables.load(session)
    if not tables.has(indicator, sex):
        return None
    xs = tables._xs[(indicator, sex)]
    step = max(1, len(xs) // max_points)
    pick = xs[::step] + ([xs[-1]] if xs[-1] not in xs[::step] else [])
    out = {"x": [], "sd": {str(k): [] for k in range(-3, 4)}}
    for x in pick:
        L, M, S = tables.get(indicator, sex, x)
        out["x"].append(round(x / 10.0, 1) if indicator in ("wfl", "wfh") else round(x / 30.4375, 1))
        for k in range(-3, 4):
            out["sd"][str(k)].append(round(lms.cutoff(L, M, S, k), 3))
    return out


def weight_for_z_aged(session, sex, length_mm, mode, corr_age_days, z):
    """Inverse of compute_wfl (same table choice and lying/standing adjustment). Used by the seed script only."""
    if not tables.loaded:
        tables.load(session)
    ind, x = "wfl", length_mm
    if corr_age_days is not None and corr_age_days / 30.4375 >= 24:
        ind, x = "wfh", length_mm - (LYING_STANDING_MM if mode == 0 else 0)
    elif corr_age_days is not None and mode == 1:
        x += LYING_STANDING_MM
    row = tables.get(ind, sex, x)
    return None if row is None else lms.y_for_z(*row, z) * 1000.0


def length_for_z(session, sex, age_days, z):
    """Length (mm) at a given length-for-age z. Used by the seed script only."""
    if not tables.loaded:
        tables.load(session)
    row = tables.get("lhfa", sex, int(round(age_days)))
    return None if row is None else lms.y_for_z(*row, z) * 10.0
