from ..config import settings as S


def check(w, l, prev, t_cur, dup_recent: bool, sex_mismatch: bool) -> list[str]:
    """prev: latest earlier measurement (obj with w,l,measured_at_est) or None."""
    f = []
    if not (S.soft_w_min_g <= w <= S.soft_w_max_g):
        f.append("W_RANGE")
    if not (S.soft_l_min_mm <= l <= S.soft_l_max_mm):
        f.append("L_RANGE")
    if prev is not None:
        days = max((t_cur - prev.measured_at_est) / 86400.0, 0)
        if days <= S.plaus_jump_days and prev.w and abs(w - prev.w) / prev.w * 100 > S.plaus_jump_pct:
            f.append("WEIGHT_JUMP")
        if days <= 90 and (prev.l - l) > S.plaus_length_shrink_mm:
            f.append("LENGTH_SHRINK")
    if dup_recent:
        f.append("DUP_RECENT")
    if sex_mismatch:
        f.append("SEX_MISMATCH")
    return f
