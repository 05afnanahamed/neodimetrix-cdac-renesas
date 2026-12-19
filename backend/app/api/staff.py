import json
from datetime import datetime, timezone
from fastapi import APIRouter, Depends, Header, HTTPException, Request
from pydantic import BaseModel
from sqlalchemy import func, or_, select
from sqlalchemy.orm import Session
from ..config import settings
from ..db import get_session
from ..models import Alert, AuditLog, Child, Device, Facility, FollowupNote, Measurement, User, now
from ..clinical import who
from ..ratelimit import limiter
from ..security import (bcn_hash, decrypt, decode_jwt, encrypt, hash_password, hash_token, ip_hash, make_jwt, mask_bcn, new_token, norm_bcn, verify_password)
from ..services.ingest import BCN_RE, recompute_child

router = APIRouter(tags=["staff"])
NOTICE = "Screening aid, not a diagnosis."


def audit(session, actor, action, entity="", eid="", ip=""):
    if str(actor).startswith("guest@"):
        return  # anonymous demo visitors cannot write anything, so they are not audited
    session.add(AuditLog(actor=actor, action=action, entity=entity, entity_id=str(eid), ip_hash=ip))


def current_user(authorization: str = Header(default=""), session: Session = Depends(get_session)) -> User:
    if not authorization.lower().startswith("bearer "):
        raise HTTPException(401, "not authenticated")
    try:
        p = decode_jwt(authorization[7:])
    except Exception:
        raise HTTPException(401, "bad token")
    u = session.get(User, int(p["sub"]))
    if not u or not u.active:
        raise HTTPException(401, "inactive")
    return u


def need(*roles):
    def dep(u: User = Depends(current_user)):
        if u.role not in roles:
            raise HTTPException(403, "forbidden")  # RBAC enforced server-side
        return u
    return dep


STAFF = ("admin", "clinician", "field_worker")
VIEW = STAFF + ("guest",)   # read-only endpoints: the public-demo guest may call these, never a write endpoint


class Login(BaseModel):
    email: str
    password: str


@router.post("/auth/login")
def login(b: Login, request: Request, session: Session = Depends(get_session)):
    u = session.scalar(select(User).where(User.email == b.email.lower().strip()))
    ip = ip_hash(request.client.host if request.client else "?")
    if not limiter.allow("login:" + ip, settings.login_fail_per_min):
        raise HTTPException(429, "too many attempts, wait a minute")
    if not u or not u.active or not verify_password(u.pw_hash, b.password):
        audit(session, b.email[:40], "login_fail", ip=ip)
        session.commit()
        raise HTTPException(401, "invalid credentials")
    audit(session, u.email, "login", "user", u.id, ip)
    session.commit()
    return {"access_token": make_jwt(u.id, u.role), "role": u.role, "locale": u.locale, "notice": NOTICE}


@router.get("/me")
def me(u: User = Depends(current_user)):
    return {"id": u.id, "email": u.email, "role": u.role, "locale": u.locale,
            "instance": settings.instance_title, "profile": settings.project_profile, "notice": NOTICE}


GUEST_EMAIL = "guest@demo.invalid"


@router.post("/auth/guest")
def guest_login(request: Request, session: Session = Depends(get_session)):
    """No-password READ-ONLY demo access. Exists only when NDM_PUBLIC_DEMO=true."""
    if not settings.public_demo:
        raise HTTPException(404, "demo mode is off")
    ip = ip_hash(request.client.host if request.client else "?")
    if not limiter.allow("guest:" + ip, 30):
        raise HTTPException(429, "too many attempts, wait a minute")
    u = session.scalar(select(User).where(User.email == GUEST_EMAIL))
    if not u:
        u = User(email=GUEST_EMAIL, pw_hash=hash_password(new_token()), role="guest")  # random password nobody knows
        session.add(u)
        session.commit()
    return {"access_token": make_jwt(u.id, "guest"), "role": "guest", "notice": NOTICE}


@router.get("/public/info", tags=["public"])
def public_info(session: Session = Depends(get_session)):
    """What the landing page may show without logging in. Counts only when demo mode is on (synthetic data)."""
    out = {"title": settings.instance_title, "profile": settings.project_profile, "demo": settings.public_demo}
    if settings.public_demo:
        out["children"] = session.scalar(select(func.count()).select_from(Child))
        out["screenings"] = session.scalar(select(func.count()).select_from(Measurement))
        out["devices"] = session.scalar(select(func.count()).select_from(Device))
        for c in session.scalars(select(Child).where(Child.consent == True, Child.dob.is_not(None)).order_by(Child.id).limit(50)):  # noqa: E712
            b = decrypt(c.bcn_enc)
            if b.startswith("SYN"):   # only ever a SYNTHETIC child
                out["parent_demo"] = {"bcn": b, "dob": c.dob.isoformat()}
                break
    return out


# ---- devices (admin) ----
class DevIn(BaseModel):
    dev_code: str
    platform: str
    facility_id: int | None = None
    hmac: bool = False
    hmac_required: bool = False


def _dev_out(d):
    return {"id": d.id, "dev_code": d.dev_code, "platform": d.platform, "status": d.status, "last_seen": d.last_seen,
            "battery_mv": d.battery_mv, "queue_depth": d.queue_depth, "firmware": d.firmware,
            "facility_id": d.facility_id, "hmac": bool(d.hmac_secret_enc), "hmac_required": d.hmac_required}


def create_device(session, dev_code, platform, facility_id=None, hmac=False, hmac_required=False):
    if platform not in (settings.project_profile, "simulator"):
        raise ValueError(f"this instance accepts only '{settings.project_profile}' or 'simulator' devices")
    if session.scalar(select(Device).where(Device.dev_code == dev_code)):
        raise ValueError("dev_code exists")
    tok = new_token()
    sec = new_token() if hmac or hmac_required else None
    d = Device(dev_code=dev_code, platform=platform, token_hash=hash_token(tok), facility_id=facility_id,
               hmac_secret_enc=encrypt(sec) if sec else None, hmac_required=hmac_required)
    session.add(d)
    session.commit()
    return d, tok, sec


@router.post("/devices")
def add_device(b: DevIn, u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    try:
        d, tok, sec = create_device(session, b.dev_code, b.platform, b.facility_id, b.hmac, b.hmac_required)
    except ValueError as e:
        raise HTTPException(400, str(e))
    audit(session, u.email, "device_create", "device", d.id)
    session.commit()
    return {**_dev_out(d), "token": tok, "hmac_secret": sec, "note": "token shown once; store it safely"}


@router.get("/devices")
def list_devices(u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    t = now()
    return [{**_dev_out(d), "online": bool(d.last_seen and t - d.last_seen < 900)} for d in session.scalars(select(Device))]


@router.post("/devices/{did}/rotate")
def rotate(did: int, u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    d = session.get(Device, did) or (_ for _ in ()).throw(HTTPException(404))
    tok = new_token()
    d.token_hash, d.status = hash_token(tok), "active"
    audit(session, u.email, "device_rotate", "device", did)
    session.commit()
    return {"token": tok, "note": "old token no longer works"}


@router.post("/devices/{did}/revoke")
def revoke(did: int, u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    d = session.get(Device, did) or (_ for _ in ()).throw(HTTPException(404))
    d.status = "revoked"
    audit(session, u.email, "device_revoke", "device", did)
    session.commit()
    return {"ok": 1}


# ---- children ----
def _child_row(c, guest=False):
    return {"id": c.id, "name": "" if guest else c.name, "bcn_masked": mask_bcn(decrypt(c.bcn_enc)), "sex": c.sex, "dob": c.dob, "is_stub": c.is_stub,
            "last_measured_at": c.last_measured_at, "last_w": c.last_w, "last_l": c.last_l,
            "last_z": None if c.last_z is None else round(c.last_z, 2), "status": c.last_status, "trend": c.last_trend, "watch": c.last_watch}


@router.get("/children")
def children(q: str = "", status: str = "", trend: bool | None = None, sort: str = "recent", lim: int = 50,
             off: int = 0, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    st = select(Child)
    if q:
        st = st.where(or_(Child.bcn_last4 == q.strip()[-4:], Child.guardian_name.ilike(f"%{q}%"), Child.name.ilike(f"%{q}%")))
    if status:
        st = st.where(Child.last_status == status)
    if trend is not None:
        st = st.where(Child.last_trend == trend)
    order = {"recent": Child.last_measured_at.desc().nulls_last(), "z": Child.last_z.asc().nulls_last(), "id": Child.id}.get(sort, Child.id)
    total = session.scalar(select(func.count()).select_from(st.subquery()))
    rows = session.scalars(st.order_by(order).offset(off).limit(min(lim, 200))).all()
    return {"total": total, "items": [_child_row(c, u.role == "guest") for c in rows], "notice": NOTICE}


@router.get("/children/{cid}")
def child(cid: int, request: Request, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    c = session.get(Child, cid) or (_ for _ in ()).throw(HTTPException(404))
    ms = session.scalars(select(Measurement).where(Measurement.child_id == cid).order_by(Measurement.measured_at_est)).all()
    audit(session, u.email, "child_view", "child", cid)
    session.commit()
    guest = u.role == "guest"
    return {**_child_row(c, guest), "bcn": mask_bcn(decrypt(c.bcn_enc)) if guest else decrypt(c.bcn_enc),
            "gestational_age_weeks": c.gestational_age_weeks,
            "guardian_name": "" if guest else c.guardian_name, "guardian_contact": "" if guest else c.guardian_contact, "consent": c.consent,
            "facility_id": c.facility_id, "notice": NOTICE,
            "measurements": [{"id": m.id, "t": m.measured_at_est, "w": m.w, "l": m.l, "mode": m.mode, "z_srv": m.z_srv,
                              "z_wfa": m.z_wfa, "z_lhfa": m.z_lhfa, "z_bfa": m.z_bfa, "age_days": m.age_days,
                              "corrected_age_days": m.corrected_age_days,
                              "z_dev": None if m.z_dev == -32768 else m.z_dev / 100, "status": m.status,
                              "trend": m.trend_flags, "plaus": m.plaus_flags, "mismatch": m.device_mismatch,
                              "time_estimated": m.time_estimated, "indicator": m.indicator, "note": m.z_note,
                              "device": m.device_id} for m in ms]}


class ChildIn(BaseModel):
    bcn: str | None = None
    sex: int | None = None
    dob: str | None = None  # YYYY-MM-DD
    gestational_age_weeks: int | None = None
    name: str | None = None
    guardian_name: str | None = None
    guardian_contact: str | None = None
    consent: bool | None = None
    facility_id: int | None = None


def _parse_dob(v):
    from datetime import date
    try:
        d = date.fromisoformat(v)
    except Exception:
        raise HTTPException(400, "dob must be YYYY-MM-DD")
    if d > date.today() or (date.today() - d).days > 365 * 6:
        raise HTTPException(400, "dob out of range (0-6 years)")
    return d


@router.post("/children", status_code=201)
def create_child(b: ChildIn, u: User = Depends(need(*STAFF)), session: Session = Depends(get_session)):
    """Pre-register a child (so the device roster and z-scores have sex/DOB before the first visit)."""
    bcn = norm_bcn(b.bcn or "")
    if not BCN_RE.match(bcn):
        raise HTTPException(400, "birth-certificate number: 6-20 characters A-Z 0-9 - /")
    ex = session.scalar(select(Child).where(Child.bcn_hash == bcn_hash(bcn)))
    if ex:
        raise HTTPException(409, f"already registered (child id {ex.id}); use PATCH to complete it")
    if b.sex not in (1, 2):
        raise HTTPException(400, "sex must be 1 (male) or 2 (female)")
    c = Child(bcn_hash=bcn_hash(bcn), bcn_enc=encrypt(bcn), bcn_last4=bcn[-4:], sex=b.sex,
              dob=_parse_dob(b.dob) if b.dob else None, gestational_age_weeks=b.gestational_age_weeks,
              name=(b.name or "").strip()[:120], guardian_name=b.guardian_name or "", guardian_contact=b.guardian_contact or "",
              consent=bool(b.consent), consent_at=now() if b.consent else None,
              facility_id=b.facility_id or u.facility_id, is_stub=False)
    session.add(c)
    audit(session, u.email, "child_create", "child", "")
    session.commit()
    return {"id": c.id}


@router.patch("/children/{cid}")
def patch_child(cid: int, b: ChildIn, u: User = Depends(need(*STAFF)), session: Session = Depends(get_session)):
    """Complete a stub (sex, DOB, ...). Server z-scores of past records are re-derived automatically."""
    c = session.get(Child, cid) or (_ for _ in ()).throw(HTTPException(404))
    redo = False
    if b.sex is not None:
        if b.sex not in (0, 1, 2):
            raise HTTPException(400, "bad sex")
        redo |= b.sex != c.sex
        c.sex = b.sex
    if b.dob is not None:
        d = _parse_dob(b.dob)
        redo |= d != c.dob
        c.dob = d
    if b.gestational_age_weeks is not None:
        if not (22 <= b.gestational_age_weeks <= 44):
            raise HTTPException(400, "gestational age 22-44 weeks")
        redo |= b.gestational_age_weeks != c.gestational_age_weeks
        c.gestational_age_weeks = b.gestational_age_weeks
    if b.name is not None:
        c.name = b.name.strip()[:120]
    for f in ("guardian_name", "guardian_contact", "facility_id"):
        if getattr(b, f) is not None:
            setattr(c, f, getattr(b, f))
    if b.consent is not None and b.consent != c.consent:
        c.consent, c.consent_at = b.consent, (now() if b.consent else None)
    if c.sex in (1, 2) and c.is_stub and c.dob:
        c.is_stub = False
    audit(session, u.email, "child_update", "child", cid)
    session.commit()
    n = recompute_child(session, c) if redo else 0
    return {"ok": 1, "recomputed": n}


@router.post("/children/{cid}/recompute")
def recompute(cid: int, u: User = Depends(need("admin", "clinician")), session: Session = Depends(get_session)):
    c = session.get(Child, cid) or (_ for _ in ()).throw(HTTPException(404))
    audit(session, u.email, "child_recompute", "child", cid)
    return {"recomputed": recompute_child(session, c)}


class NoteIn(BaseModel):
    text: str


@router.get("/children/{cid}/notes")
def notes(cid: int, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    rows = session.execute(select(FollowupNote, User.email).join(User, User.id == FollowupNote.author_id)
                           .where(FollowupNote.child_id == cid).order_by(FollowupNote.created_at.desc())).all()
    return [{"id": n.id, "text": n.text, "author": e, "created_at": n.created_at} for n, e in rows]


@router.post("/children/{cid}/notes", status_code=201)
def add_note(cid: int, b: NoteIn, u: User = Depends(need(*STAFF)), session: Session = Depends(get_session)):
    if not session.get(Child, cid):
        raise HTTPException(404)
    t = b.text.strip()
    if not t or len(t) > 2000:
        raise HTTPException(400, "note must be 1-2000 characters")
    n = FollowupNote(child_id=cid, author_id=u.id, text=t)
    session.add(n)
    audit(session, u.email, "note_add", "child", cid)
    session.commit()
    return {"id": n.id, "text": n.text, "author": u.email, "created_at": n.created_at}


@router.get("/who/curves")
def who_curves(indicator: str, sex: int, u: User = Depends(need(*VIEW, "parent")), session: Session = Depends(get_session)):
    c = who.curves(session, indicator, sex)
    if c is None:
        raise HTTPException(404, f"WHO table '{indicator}' for sex {sex} is not loaded")
    return {**c, "source": "WHO Child Growth Standards (LMS)", "notice": NOTICE}


@router.get("/facilities")
def facilities(u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    return [{"id": f.id, "name": f.name, "district": f.district, "state": f.state} for f in session.scalars(select(Facility))]


@router.get("/measurements/recent")
def recent(lim: int = 12, u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    rows = session.execute(select(Measurement, Child, Device).join(Child, Child.id == Measurement.child_id)
                           .join(Device, Device.id == Measurement.device_id)
                           .order_by(Measurement.received_at.desc(), Measurement.id.desc()).limit(min(lim, 50))).all()
    return [{"id": m.id, "child_id": c.id, "bcn_masked": mask_bcn(decrypt(c.bcn_enc)), "w": m.w, "l": m.l,
             "z": None if m.z_srv is None else round(m.z_srv, 2), "status": m.status, "trend": bool(m.trend_flags),
             "device": d.dev_code, "platform": d.platform, "received_at": m.received_at} for m, c, d in rows]


# ---- users (admin) and audit ----
class UserIn(BaseModel):
    email: str
    password: str
    role: str
    facility_id: int | None = None
    locale: str = "en"


@router.post("/users", status_code=201)
def add_user(b: UserIn, u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    if b.role not in STAFF:
        raise HTTPException(400, "role must be admin, clinician or field_worker")
    if len(b.password) < 10:
        raise HTTPException(400, "password must be at least 10 characters")
    if session.scalar(select(User).where(User.email == b.email.lower().strip())):
        raise HTTPException(409, "email exists")
    nu = User(email=b.email.lower().strip(), pw_hash=hash_password(b.password), role=b.role,
              facility_id=b.facility_id, locale=b.locale)
    session.add(nu)
    audit(session, u.email, "user_create", "user", "")
    session.commit()
    return {"id": nu.id}


@router.get("/users")
def list_users(u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    return [{"id": x.id, "email": x.email, "role": x.role, "active": x.active, "facility_id": x.facility_id}
            for x in session.scalars(select(User).where(User.role != "parent"))]


@router.get("/audit")
def audit_log(lim: int = 100, u: User = Depends(need("admin")), session: Session = Depends(get_session)):
    rows = session.scalars(select(AuditLog).order_by(AuditLog.id.desc()).limit(min(lim, 500))).all()
    return [{"id": a.id, "actor": a.actor, "action": a.action, "entity": a.entity, "entity_id": a.entity_id, "ts": a.ts} for a in rows]


# ---- alerts ----
class AlertPatch(BaseModel):
    status: str | None = None
    notes: str | None = None
    assignee_id: int | None = None


@router.get("/alerts")
def alerts(status: str = "open", u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    rows = session.execute(select(Alert, Child).join(Child, Child.id == Alert.child_id).where(Alert.status == status)
                           .order_by(Alert.created_at.desc()).limit(200)).all()
    return [{"id": a.id, "child_id": a.child_id, "bcn_masked": mask_bcn(decrypt(c.bcn_enc)), "type": a.type,
             "severity": a.severity, "status": a.status, "created_at": a.created_at, "notes": a.notes,
             "assignee_id": a.assignee_id, "last_z": None if c.last_z is None else round(c.last_z, 2),
             "last_w": c.last_w, "last_l": c.last_l} for a, c in rows]


@router.patch("/alerts/{aid}")
def patch_alert(aid: int, b: AlertPatch, u: User = Depends(need("admin", "clinician")), session: Session = Depends(get_session)):
    a = session.get(Alert, aid) or (_ for _ in ()).throw(HTTPException(404))
    if b.status:
        if b.status not in ("open", "acknowledged", "resolved"):
            raise HTTPException(400, "bad status")
        a.status = b.status
        a.resolved_at = now() if b.status == "resolved" else None
    if b.notes is not None:
        a.notes = b.notes
    if b.assignee_id is not None:
        a.assignee_id = b.assignee_id
    audit(session, u.email, "alert_update", "alert", aid)
    session.commit()
    return {"ok": 1}


# ---- KPIs and Device QA ----
@router.get("/stats/kpis")
def kpis(u: User = Depends(need(*VIEW)), session: Session = Depends(get_session)):
    t = now()
    off = settings.tz_offset_min * 60
    day0 = ((t + off) // 86400) * 86400 - off
    cnt = lambda *w: session.scalar(select(func.count()).select_from(Alert).where(Alert.status != "resolved", *w))
    lags = sorted(session.scalars(select(Measurement.received_at - Measurement.measured_at_est).where(
        Measurement.time_estimated == False, Measurement.received_at >= t - 86400)).all())  # noqa: E712
    lag = lags[len(lags) // 2] if lags else None  # median: robust to a few very old queued records
    return {"screenings_today": session.scalar(select(func.count()).select_from(Measurement).where(Measurement.measured_at_est >= day0)),
            "open_sam": cnt(Alert.type == "SAM"), "open_mam": cnt(Alert.type == "MAM"), "open_trend": cnt(Alert.type == "TREND"),
            "devices_online": session.scalar(select(func.count()).select_from(Device).where(Device.last_seen >= t - 900)),
            "avg_sync_lag_s": None if lag is None else int(lag),  # median; key name kept for compatibility
            "notice": NOTICE,
            "children_total": session.scalar(select(func.count()).select_from(Child)),
            "stub_children": session.scalar(select(func.count()).select_from(Child).where(Child.is_stub == True)),  # noqa: E712
            "devices_total": session.scalar(select(func.count()).select_from(Device))}


@router.get("/qa/device")
def device_qa(u: User = Depends(need("admin", "clinician", "guest")), session: Session = Depends(get_session)):
    rows = session.execute(select(Measurement, Device).join(Device, Device.id == Measurement.device_id)
                           .where(Measurement.z_dev != -32768, Measurement.z_srv.is_not(None))).all()
    per = {}
    for m, d in rows:
        p = per.setdefault(d.platform, {"n": 0, "mismatch": 0, "max_abs_dz": 0.0, "sum": 0.0})
        dz = abs(m.z_srv - m.z_dev / 100.0)
        p["n"] += 1
        p["mismatch"] += m.device_mismatch
        p["sum"] += dz
        p["max_abs_dz"] = max(p["max_abs_dz"], dz)
    summary = {k: {"n": v["n"], "mismatch": v["mismatch"], "mean_abs_dz": round(v["sum"] / v["n"], 3),
                   "max_abs_dz": round(v["max_abs_dz"], 3)} for k, v in per.items()}
    bad = session.execute(select(Measurement, Device).join(Device, Device.id == Measurement.device_id)
                          .where(Measurement.device_mismatch == True).order_by(Measurement.received_at.desc()).limit(100)).all()  # noqa: E712
    return {"threshold_z": settings.mismatch_z, "summary": summary, "notice": NOTICE,
            "mismatches": [{"measurement_id": m.id, "device": d.dev_code, "platform": d.platform, "w": m.w, "l": m.l,
                            "z_dev": m.z_dev / 100, "z_srv": round(m.z_srv, 2), "who_ref": m.who_ref} for m, d in bad]}
