import hashlib, logging, secrets
from datetime import date
from fastapi import APIRouter, Depends, HTTPException, Request
from pydantic import BaseModel
from sqlalchemy import select
from sqlalchemy.orm import Session
from ..config import settings
from ..db import get_session
from ..models import Child, Measurement, OtpCode, User, UserChild, now
from ..ratelimit import limiter
from ..security import bcn_hash, hash_password, ip_hash, make_jwt, mask_bcn, norm_bcn, decrypt
from .staff import NOTICE, audit, need

router = APIRouter(prefix="/parent", tags=["parent"])
log = logging.getLogger("ndm.parent")


class OtpReq(BaseModel):
    bcn: str
    dob: str  # YYYY-MM-DD


class OtpVerify(OtpReq):
    code: str


def _find(session, bcn, dob):
    try:
        d = date.fromisoformat(dob)
    except Exception:
        return None
    c = session.scalar(select(Child).where(Child.bcn_hash == bcn_hash(norm_bcn(bcn))))
    return c if c and c.dob == d else None


def _h(code, cid):
    return hashlib.sha256(f"{settings.secret_key}:{cid}:{code}".encode()).hexdigest()


@router.post("/otp")
def request_otp(b: OtpReq, request: Request, session: Session = Depends(get_session)):
    """Step 1: birth-certificate number AND date of birth must both match. The answer never reveals whether they did."""
    ip = ip_hash(request.client.host if request.client else "?")
    if not limiter.allow("otp:" + ip, 6):
        raise HTTPException(429, "too many attempts, wait a minute")
    c = _find(session, b.bcn, b.dob)
    out = {"ok": 1, "message": "If the details match, a code has been sent."}
    if c and c.consent:
        code = f"{secrets.randbelow(10**6):06d}"
        session.add(OtpCode(child_id=c.id, code_hash=_h(code, c.id), expires_at=now() + settings.otp_ttl_s))
        session.commit()
        log.warning("OTP STUB (no SMS provider) child=%s code=%s", mask_bcn(norm_bcn(b.bcn)), code)
        if settings.otp_dev_echo:
            out["dev_code"] = code  # DEMO ONLY
    return out


@router.post("/verify")
def verify(b: OtpVerify, request: Request, session: Session = Depends(get_session)):
    ip = ip_hash(request.client.host if request.client else "?")
    if not limiter.allow("otpv:" + ip, 10):
        raise HTTPException(429, "too many attempts, wait a minute")
    c = _find(session, b.bcn, b.dob)
    bad = HTTPException(401, "invalid or expired code")
    if not c or not c.consent:
        raise bad
    o = session.scalar(select(OtpCode).where(OtpCode.child_id == c.id, OtpCode.used == False, OtpCode.expires_at > now())  # noqa: E712
                       .order_by(OtpCode.id.desc()).limit(1))
    if not o or o.attempts >= 5:
        raise bad
    o.attempts += 1
    if _h(b.code.strip(), c.id) != o.code_hash:
        session.commit()
        raise bad
    o.used = True
    email = f"parent-{c.id}@parent.invalid"
    u = session.scalar(select(User).where(User.email == email))
    if not u:
        u = User(email=email, pw_hash=hash_password(secrets.token_urlsafe(24)), role="parent", facility_id=c.facility_id)
        session.add(u)
        session.flush()
        session.add(UserChild(user_id=u.id, child_id=c.id))
    audit(session, f"parent:{c.id}", "parent_login", "child", c.id, ip)
    session.commit()
    return {"access_token": make_jwt(u.id, "parent"), "role": "parent"}


def parent_status(c: Child) -> str:
    if c.last_measured_at is None:
        return "no_data"
    return "needs_attention" if (c.last_status in ("sam", "mam") or c.last_trend) else "on_track"


@router.get("/child")
def my_child(u: User = Depends(need("parent")), session: Session = Depends(get_session)):
    link = session.scalar(select(UserChild).where(UserChild.user_id == u.id))
    c = session.get(Child, link.child_id) if link else None
    if not c or not c.consent:
        raise HTTPException(403, "access not available")
    ms = session.scalars(select(Measurement).where(Measurement.child_id == c.id).order_by(Measurement.measured_at_est)).all()
    audit(session, f"parent:{c.id}", "parent_view", "child", c.id)
    session.commit()
    return {"status": parent_status(c), "sex": c.sex, "bcn_masked": mask_bcn(decrypt(c.bcn_enc)),
            "last_measured_at": c.last_measured_at, "notice": NOTICE,
            "points": [{"t": m.measured_at_est, "w": m.w, "l": m.l, "z": None if m.z_srv is None else round(m.z_srv, 2)} for m in ms]}
