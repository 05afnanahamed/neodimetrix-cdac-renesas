"""Trend engine. EVERY threshold is configuration and NEEDS CLINICAL VALIDATION."""
from dataclasses import dataclass
from ..config import settings as S


@dataclass
class Point:
    t: int
    w: int
    l: int
    z: float | None


def _slope(pts):
    n = len(pts)
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    mx, my = sum(xs) / n, sum(ys) / n
    den = sum((x - mx) ** 2 for x in xs)
    if den == 0:
        return None
    b = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / den
    return b, my - b * mx


def evaluate_trend(points: list[Point]) -> dict:
    """points: chronological, last = current visit."""
    out = {"flags": [], "danger": False, "watch": False, "details": {}}
    if len(points) < 2:
        return out
    cur, prev = points[-1], points[-2]
    dt = (cur.t - prev.t) / 86400.0
    if dt >= 1:
        out["details"]["velocity_g_per_day"] = round((cur.w - prev.w) / dt, 1)
    if dt > 0 and cur.w < prev.w * (1 - S.trend_weight_loss_pct / 100.0):
        out["flags"].append("WEIGHT_LOSS")
    if cur.z is not None and prev.z is not None and (prev.z - cur.z) >= S.trend_z_drop:
        out["flags"].append("Z_DROP")
    older = [p for p in points[:-1] if cur.t - p.t >= S.trend_stagnation_days * 86400]
    if older and (cur.w - older[-1].w) < S.trend_stagnation_min_gain_g:
        out["flags"].append("STAGNATION")
    zp = [(p.t / 86400.0, p.z) for p in points[-S.trend_proj_points:] if p.z is not None]
    if len(zp) >= S.trend_proj_min_points and (zp[-1][0] - zp[0][0]) >= S.trend_proj_min_span_days:
        fit = _slope(zp)
        if fit and fit[0] < 0:
            b, a = fit
            pred = a + b * (zp[-1][0] + S.trend_proj_horizon_days)
            out["details"]["z_slope_per_day"] = round(b, 4)
            out["details"]["z_projected"] = round(pred, 2)
            if cur.z is not None:
                if cur.z >= S.sam_z and pred < S.sam_z:
                    out["flags"].append("PROJ_SAM")
                elif cur.z >= S.mam_z and pred < S.mam_z:
                    out["flags"].append("PROJ_MAM")
    out["danger"] = bool(out["flags"])
    # early watch: a smaller z drop than the danger threshold. Informational only: never an alert, never in "flags".
    if (not out["danger"] and cur.z is not None and prev.z is not None
            and (prev.z - cur.z) >= S.trend_watch_z_drop):
        out["watch"] = True
    return out
