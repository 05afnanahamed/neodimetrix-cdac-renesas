import hashlib, json, logging, re
from datetime import date, datetime, timezone
from sqlalchemy import func, select
from .. import events
from ..clinical import plausibility, who
from ..clinical.trend import Point, evaluate_trend
from ..config import settings as S
from ..flags import *
from ..models import Alert, Child, Device, Measurement, SyncBatch, now
from ..security import bcn_hash, encrypt, mask_bcn, norm_bcn

log = logging.getLogger("ndm.ingest")
BCN_RE = re.compile(r"^[A-Z0-9\-/]{6,20}$")
NAME_RE = re.compile(r"^[A-Za-z0-9 .'/\-]{1,60}$")   # keypad-friendly; "/" allowed (S/O, D/O); no comma (CSV-safe)
DOB_MAX_DAYS = 365 * 6                              # same 0-6 year window as the portal


class Bad(Exception):
    def __init__(self, c):
        self.c = c


def _int(d, k, lo, hi, default=None, required=False):
    v = d.get(k)
    if v is None:
        if required:
            raise Bad(C_SCHEMA)
        return default
    if isinstance(v, bool) or not isinstance(v, int) or v < lo or v > hi:
        raise Bad(C_SCHEMA)
    return v


def parse_profile(d: dict):
    """Optional patient profile sent by an offline-registered device: name (text) and dob (YYYY-MM-DD).
    Absent or empty -> None. Malformed -> the record is rejected (C_SCHEMA); a future / older-than-6-years DOB -> C_RANGE."""
    name, dob = d.get("name"), d.get("dob")
    if name is not None:
        if not isinstance(name, str):
            raise Bad(C_SCHEMA)
        name = " ".join(name.split())
        if name and not NAME_RE.match(name):
            raise Bad(C_SCHEMA)
    if dob is not None:
        if not isinstance(dob, str):
            raise Bad(C_SCHEMA)
        if dob.strip():
            if not re.match(r"^\d{4}-\d{2}-\d{2}$", dob):
                raise Bad(C_SCHEMA)
            try:
                dob = date.fromisoformat(dob)
            except ValueError:
                raise Bad(C_SCHEMA)
            if dob > date.today() or (date.today() - dob).days > DOB_MAX_DAYS:
                raise Bad(C_RANGE)
        else:
            dob = None
    return (name or None), dob


def parse_record(d: dict, dev_code: str) -> dict:
    if not isinstance(d, dict):
        raise Bad(C_SCHEMA)
    r = dict(
        seq=_int(d, "seq", 0, 2**32 - 1, required=True), ep=_int(d, "ep", 0, 65535, 0),
        sex=_int(d, "sex", 0, 2, 0), w=_int(d, "w", 0, 65535, required=True),
        l=_int(d, "l", 0, 65535, required=True), mode=_int(d, "mode", 0, 1, 0),
        tmp=_int(d, "tmp", -1000, 1000, None), bat=_int(d, "bat", 0, 65535, 0),
        z=_int(d, "z", -32768, 32767, Z_NONE), fl=_int(d, "fl", 0, 65535, 0),
        t=_int(d, "t", 0, 2**32 - 1, 0), tq=_int(d, "tq", 0, 3, 0), m=_int(d, "m", 0, 2**32 - 1, None),
    )
    r["name"], r["dob"] = parse_profile(d)
    bcn = d.get("bcn")
    fw = d.get("fw", "")
    if not isinstance(bcn, str):
        raise Bad(C_SCHEMA)
    if not isinstance(fw, str) or len(fw) > 12:
        raise Bad(C_SCHEMA)
    bcn = norm_bcn(bcn)
    if not BCN_RE.match(bcn):
        raise Bad(C_BCN)
    r["bcn"], r["fw"] = bcn, fw
    r["uid"] = f"{dev_code}-{r['seq']}" if r["ep"] == 0 else f"{dev_code}-{r['ep']}-{r['seq']}"
    if "uid" in d and d["uid"] != r["uid"]:
        raise Bad(C_SCHEMA)
    if not (S.hard_w_min_g <= r["w"] <= S.hard_w_max_g and S.hard_l_min_mm <= r["l"] <= S.hard_l_max_mm):
        raise Bad(C_RANGE)
    key = json.dumps([r[k] for k in ("bcn", "sex", "w", "l", "mode", "tmp", "bat", "z", "fl", "t", "tq", "m")])
    r["hash"] = hashlib.sha256(key.encode()).hexdigest()
    return r


def estimate_time(r, mn, received_at):
    if r["t"] >= 1_600_000_000:
        return r["t"], r["tq"] == 0
    if mn is not None and r["m"] is not None and 0 <= mn - r["m"] <= 86_400_000 * 30:
        return received_at - (mn - r["m"]) // 1000, True
    return received_at, True


def get_or_create_child(session, device, r):
    h = bcn_hash(r["bcn"])
    c = session.scalar(select(Child).where(Child.bcn_hash == h))
    if c is None:
        c = Child(bcn_hash=h, bcn_enc=encrypt(r["bcn"]), bcn_last4=r["bcn"][-4:], sex=r["sex"],
                  name=r["name"] or "", dob=r["dob"], facility_id=device.facility_id, is_stub=True)
        session.add(c)
        session.flush()
        log.info("stub child created %s", mask_bcn(r["bcn"]))
    return c


def apply_profile(child, r) -> bool:
    """Fill name / DOB / sex that the child record still lacks. Never overwrite what staff entered in the portal
    (a different value is only logged). Returns True when sex or DOB was newly learned (older visits need re-deriving)."""
    learned = False
    if r["name"]:
        if not child.name:
            child.name = r["name"]
        elif child.name != r["name"]:
            log.info("device name differs from portal name for child %s (kept portal value)", child.id)
    if r["dob"]:
        if child.dob is None:
            child.dob, learned = r["dob"], True
        elif child.dob != r["dob"]:
            log.info("device DOB differs from portal DOB for child %s (kept portal value)", child.id)
    if child.sex == 0 and r["sex"] in (1, 2):
        child.sex, learned = r["sex"], True
    if child.is_stub and child.sex in (1, 2) and child.dob:
        child.is_stub = False
    return learned


def _ages(child, t_est):
    if not child.dob:
        return None, None
    age = (datetime.fromtimestamp(t_est, timezone.utc).date() - child.dob).days
    corr = age
    if child.gestational_age_weeks and child.gestational_age_weeks < S.preterm_ga_cutoff_weeks and age < 730:
        corr = age - (40 - child.gestational_age_weeks) * 7
    return age, corr


def analyze(session, child, *, w, l, mode, sex_rec, t_est, z_dev, fl_dev, t_flag, self_id=None) -> dict:
    """All derived (server-side) values for one measurement. Used by ingest and by recompute."""
    age, corr = _ages(child, t_est)
    zr = who.compute_wfl(session, child.sex, l, w, mode, corr)
    zwfa = who.compute_wfa(session, child.sex, w, corr) if corr is not None else None
    zlh = who.compute_lhfa(session, child.sex, l, mode, corr) if corr is not None else None
    zbfa = who.compute_bfa(session, child.sex, w, l, mode, corr) if corr is not None else None
    status = who.status_from_z(zr.z)
    q = select(Measurement).where(Measurement.child_id == child.id, Measurement.measured_at_est < t_est)
    if self_id:
        q = q.where(Measurement.id != self_id)
    prevs = session.scalars(q.order_by(Measurement.measured_at_est.desc()).limit(S.trend_proj_points)).all()
    dq = select(func.count()).select_from(Measurement).where(
        Measurement.child_id == child.id,
        Measurement.measured_at_est.between(t_est - S.plaus_dup_minutes * 60, t_est + S.plaus_dup_minutes * 60))
    if self_id:
        dq = dq.where(Measurement.id != self_id)
    sex_mismatch = bool(child.sex and sex_rec and child.sex != sex_rec)
    plaus = plausibility.check(w, l, prevs[0] if prevs else None, t_est, session.scalar(dq) > 0, sex_mismatch)
    # WHO 'biologically implausible value' limits (anthro package) and its rule that standing height under 9 months is implausible
    if zr.z is not None and abs(zr.z) > 5:
        plaus.append("WFL_Z_EXTREME")
    if zwfa is not None and (zwfa < -6 or zwfa > 5):
        plaus.append("WFA_Z_EXTREME")
    if zlh is not None and abs(zlh) > 6:
        plaus.append("LHFA_Z_EXTREME")
    if zbfa is not None and abs(zbfa) > 5:
        plaus.append("BFA_Z_EXTREME")
    if mode == 1 and age is not None and age < 274:
        plaus.append("STANDING_UNDER_9M")
    pts = [Point(p.measured_at_est, p.w, p.l, p.z_srv) for p in reversed(prevs)] + [Point(t_est, w, l, zr.z)]
    tr = evaluate_trend(pts)
    mismatch = zr.z is not None and z_dev != Z_NONE and abs(zr.z - z_dev / 100.0) > S.mismatch_z
    f = 0
    f |= FL_SAM if status == "sam" else FL_MAM if status == "mam" else 0
    f |= FL_TREND_DANGER if tr["danger"] else 0
    f |= FL_WATCH if tr["watch"] else 0
    f |= (fl_dev & (FL_LOW_BATTERY | FL_UNSTABLE)) | (FL_SEX_UNKNOWN if zr.note == "needs_sex" else 0)
    f |= FL_OUT_OF_RANGE if zr.note == "out_of_table" or "W_RANGE" in plaus or "L_RANGE" in plaus else 0
    f |= FL_DEVICE_MISMATCH if mismatch else 0
    f |= FL_TIME_ESTIMATED if t_flag else 0
    f |= FL_PLAUSIBILITY if plaus else 0
    return dict(age_days=age, corrected_age_days=corr, indicator=zr.indicator, z_srv=zr.z, z_note=zr.note,
                z_wfa=zwfa, z_lhfa=zlh, z_bfa=zbfa, status=status, srv_flags=f, trend_flags=",".join(tr["flags"]),
                plaus_flags=",".join(plaus), device_mismatch=bool(mismatch), who_ref=who.WHO_REF)


def _upsert_alert(session, child, meas, typ, sev):
    a = session.scalar(select(Alert).where(Alert.child_id == child.id, Alert.type == typ, Alert.status != "resolved"))
    if a:
        a.measurement_id = meas.id
    else:
        session.add(Alert(child_id=child.id, measurement_id=meas.id, type=typ, severity=sev))


def refresh_child_latest(session, child):
    """Denormalise the latest visit onto the child row and keep alerts in step with it."""
    m = session.scalar(select(Measurement).where(Measurement.child_id == child.id)
                       .order_by(Measurement.measured_at_est.desc(), Measurement.id.desc()).limit(1))
    if m is None:
        return
    child.last_measurement_id, child.last_measured_at = m.id, m.measured_at_est
    child.last_w, child.last_l, child.last_z = m.w, m.l, m.z_srv
    child.last_status, child.last_trend = m.status, bool(m.trend_flags)
    child.last_watch = bool(m.srv_flags & FL_WATCH) and not m.trend_flags
    active = {"SAM": m.status == "sam", "MAM": m.status == "mam", "TREND": bool(m.trend_flags)}
    for typ, on in active.items():
        if on:
            _upsert_alert(session, child, m, typ, "high" if typ == "SAM" else "medium")
        else:  # latest visit no longer meets the condition: close it and keep an audit note
            for a in session.scalars(select(Alert).where(Alert.child_id == child.id, Alert.type == typ, Alert.status != "resolved")):
                a.status, a.resolved_at = "resolved", now()
                a.notes = (a.notes + " | " if a.notes else "") + "auto-resolved: latest visit no longer meets criteria"


def recompute_child(session, child) -> int:
    """Re-derive every server value for a child (e.g. after sex/dob/gestational age was completed)."""
    ms = session.scalars(select(Measurement).where(Measurement.child_id == child.id).order_by(Measurement.measured_at_est, Measurement.id)).all()
    for m in ms:
        a = analyze(session, child, w=m.w, l=m.l, mode=m.mode, sex_rec=m.sex_rec, t_est=m.measured_at_est,
                    z_dev=m.z_dev, fl_dev=m.fl_dev, t_flag=m.time_estimated, self_id=m.id)
        for k, v in a.items():
            setattr(m, k, v)
        session.flush()
    refresh_child_latest(session, child)
    session.commit()
    events.bump("recompute")
    return len(ms)


def process_record(session, device, batch, r, mn, received_at):
    ex = session.scalar(select(Measurement).where(Measurement.uid == r["uid"]))
    if ex:
        return (K_DUP, C_NONE) if ex.payload_hash == r["hash"] else (K_REJ, C_CONFLICT)
    existed = session.scalar(select(Child.id).where(Child.bcn_hash == bcn_hash(r["bcn"]))) is not None
    child = get_or_create_child(session, device, r)
    learned = apply_profile(child, r)
    t_est, t_flag = estimate_time(r, mn, received_at)
    a = analyze(session, child, w=r["w"], l=r["l"], mode=r["mode"], sex_rec=r["sex"], t_est=t_est,
                z_dev=r["z"], fl_dev=r["fl"], t_flag=t_flag)
    m = Measurement(uid=r["uid"], child_id=child.id, device_id=device.id, batch_id=batch.id, seq=r["seq"], ep=r["ep"],
                    payload_hash=r["hash"], sex_rec=r["sex"], w=r["w"], l=r["l"], mode=r["mode"], tmp=r["tmp"],
                    bat=r["bat"], z_dev=r["z"], fl_dev=r["fl"], t_dev=r["t"], tq=r["tq"], m=r["m"], fw=r["fw"],
                    received_at=received_at, measured_at_est=t_est, time_estimated=t_flag, **a)
    session.add(m)
    session.flush()
    refresh_child_latest(session, child)
    device.battery_mv = r["bat"] or device.battery_mv
    device.firmware = r["fw"] or device.firmware
    session.commit()
    if learned and existed:      # sex / DOB just became known: re-derive this child's earlier visits too
        recompute_child(session, child)
    return K_OK, C_NONE


def process_batch(session, device, body: dict, nbytes: int, iph: str, received_at: int | None = None):
    received_at = received_at or now()
    recs = body["r"]
    mn = body.get("mn")
    mn = mn if isinstance(mn, int) and not isinstance(mn, bool) and mn >= 0 else None
    batch = SyncBatch(device_id=device.id, received_at=received_at, n_records=len(recs), bytes=nbytes, ip_hash=iph)
    session.add(batch)
    session.commit()
    out, ok, dup, rej = [], 0, 0, 0
    for raw in recs:
        seq, ep = (raw.get("seq", -1), raw.get("ep", 0)) if isinstance(raw, dict) else (-1, 0)
        try:
            r = parse_record(raw, device.dev_code)
            k, c = process_record(session, device, batch, r, mn, received_at)
        except Bad as e:
            session.rollback()
            k, c = K_REJ, e.c
        except Exception:
            session.rollback()
            log.exception("record failed")
            k, c = K_REJ, C_OTHER
        ok += k == K_OK
        dup += k == K_DUP
        rej += k == K_REJ
        out.append((seq if isinstance(seq, int) else -1, ep if isinstance(ep, int) else 0, k, c))
    batch = session.get(SyncBatch, batch.id)
    batch.n_ok, batch.n_dup, batch.n_rej = ok, dup, rej
    session.commit()
    if ok:
        events.bump("ingest")
    return out
