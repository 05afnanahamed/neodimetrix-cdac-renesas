import json
from fastapi import APIRouter, Depends, Request, Response
from sqlalchemy import func, select
from sqlalchemy.orm import Session
from ..config import settings
from ..db import get_session
from ..flags import Z_NONE
from ..models import Child, Device, Measurement, now
from ..ratelimit import limiter
from ..security import bcn_hash, decrypt, hash_token, ip_hash, norm_bcn, verify_sig
from ..services.ingest import BCN_RE, process_batch

router = APIRouter(prefix="/device", tags=["device"])
HDR = {"Connection": "close", "Cache-Control": "no-store"}


class DeviceError(Exception):
    def __init__(self, status, code, headers=None):
        self.status, self.code, self.headers = status, code, headers or {}


def reply(obj, status=200):
    body = json.dumps(obj, separators=(",", ":"))
    return Response(body, status_code=status, media_type="application/json", headers=HDR)


def csv_reply(lines, status=200):
    return Response("\n".join(lines) + "\n", status_code=status, media_type="text/plain", headers=HDR)


def device_auth(request: Request, session: Session = Depends(get_session)) -> Device:
    proto = request.headers.get("x-forwarded-proto", request.url.scheme)
    if proto != "https" and not settings.allow_plain_http:
        raise DeviceError(403, "https")
    ip = request.client.host if request.client else "?"
    if not limiter.allow("fail-peek:" + ip, settings.auth_fail_per_min * 20):
        raise DeviceError(429, "rate", {"Retry-After": "60"})
    h = request.headers.get("authorization", "")
    tok = h[7:].strip() if h.lower().startswith("bearer ") else ""
    if not tok and settings.allow_query_token and request.method == "POST" and request.url.path.endswith("/device/records"):
        # DA16600 AT+NWHTC cannot add headers. Opt-in (NDM_ALLOW_QUERY_TOKEN=true) and ONLY for uploading records, so a token that
        # leaks from a URL can write measurements but cannot read the roster or history. The access log redacts it (main.py).
        tok = request.query_params.get("token", "").strip()
    dev = None
    if tok:
        dev = session.scalar(select(Device).where(Device.token_hash == hash_token(tok)))
    if not dev or dev.status != "active" or dev.platform not in (settings.project_profile, "simulator"):
        if not limiter.allow("fail:" + ip, settings.auth_fail_per_min):
            raise DeviceError(429, "rate", {"Retry-After": "60"})
        raise DeviceError(401, "auth")
    if not limiter.allow(f"dev:{dev.id}", settings.rate_limit_per_min):
        raise DeviceError(429, "rate", {"Retry-After": "30"})
    dev.last_seen = now()
    session.commit()
    return dev


_REC_DOC = {"type": "object", "required": ["seq", "bcn", "w", "l"], "properties": {
    "seq": {"type": "integer"}, "ep": {"type": "integer", "default": 0}, "bcn": {"type": "string"},
    "sex": {"type": "integer", "enum": [0, 1, 2]}, "w": {"type": "integer", "description": "grams"},
    "l": {"type": "integer", "description": "millimetres"}, "mode": {"type": "integer", "enum": [0, 1]},
    "tmp": {"type": "integer", "description": "C x10"}, "bat": {"type": "integer", "description": "mV"},
    "z": {"type": "integer", "description": "device WFL z x100; -32768 = not computed"},
    "fl": {"type": "integer"}, "t": {"type": "integer"}, "tq": {"type": "integer"},
    "m": {"type": "integer", "description": "ms since boot"}, "fw": {"type": "string"},
    "name": {"type": "string", "description": "optional child name, <=60 chars of A-Z a-z 0-9 space . ' / -  (no comma)"},
    "dob": {"type": "string", "description": "optional date of birth YYYY-MM-DD (0-6 years back)"}}}
_BATCH_DOC = {"requestBody": {"required": True, "content": {"application/json": {"schema": {
    "type": "object", "required": ["dev", "r"], "properties": {
        "dev": {"type": "string"}, "mn": {"type": "integer", "description": "device monotonic ms at send time"},
        "r": {"type": "array", "maxItems": 20, "items": _REC_DOC}}}}}}}


@router.post("/records", openapi_extra=_BATCH_DOC, summary="Batch ingest (<=20 records), per-record ack")
async def post_records(request: Request, fmt: str = "json", dev: Device = Depends(device_auth),
                       session: Session = Depends(get_session)):
    cl = request.headers.get("content-length")
    if cl and cl.isdigit() and int(cl) > settings.max_body_bytes:
        raise DeviceError(413, "size")
    raw = await request.body()
    if len(raw) > settings.max_body_bytes:
        raise DeviceError(413, "size")
    sig = request.headers.get("x-sig")
    if dev.hmac_secret_enc and (sig or dev.hmac_required):
        if not sig or not verify_sig(decrypt(dev.hmac_secret_enc), raw, sig):
            raise DeviceError(401, "sig")
    elif dev.hmac_required:
        raise DeviceError(401, "sig")
    try:
        body = json.loads(raw)
    except Exception:
        raise DeviceError(400, "json")
    if not isinstance(body, dict) or not isinstance(body.get("r"), list) or not body["r"]:
        raise DeviceError(400, "schema")
    if body.get("dev") != dev.dev_code:
        raise DeviceError(403, "dev")
    if len(body["r"]) > settings.max_batch:
        raise DeviceError(413, "batch")
    res = process_batch(session, dev, body, len(raw), ip_hash(request.client.host if request.client else "?"))
    if fmt == "csv":
        return csv_reply([f"{k},{c}" for (_s, _e, k, c) in res])  # one line per request record, same order
    items = []
    for s, e, k, c in res:
        o = {"s": s, "k": k}
        if c:
            o["c"] = c
        if e:
            o["e"] = e
        items.append(o)
    return reply({"ok": 1, "ts": now(), "r": items})


def _csv_text(s: str) -> str:
    """Names may come from the portal (any characters): keep device CSV lines parseable."""
    return " ".join((s or "").replace(",", " ").split())


def _dob_int(c) -> int:
    return int(c.dob.strftime("%Y%m%d")) if c and c.dob else 0


def _history(session, bcn, n, fmt):
    bcn = norm_bcn(bcn)
    if not BCN_RE.match(bcn):
        raise DeviceError(400, "bcn")
    n = max(1, min(n, 10))
    c = session.scalar(select(Child).where(Child.bcn_hash == bcn_hash(bcn)))
    rows = []
    if c:
        rows = session.scalars(select(Measurement).where(Measurement.child_id == c.id)
                               .order_by(Measurement.measured_at_est.desc()).limit(n)).all()
    sex = c.sex if c else 0
    dob, name = _dob_int(c), (c.name if c else "")

    def zx(m):
        return Z_NONE if m.z_srv is None else int(round(m.z_srv * 100))
    if fmt == "csv":
        # header: sex,count,dob_yyyymmdd,name  (name last: it may contain spaces). Older parsers read the first two fields only.
        return csv_reply([f"{sex},{len(rows)},{dob},{_csv_text(name)}"] + [f"{m.measured_at_est},{m.w},{m.l},{zx(m)},{m.srv_flags}" for m in rows])
    return reply({"x": sex, "n": len(rows), "d": dob, "nm": name, "h": [{"t": m.measured_at_est, "w": m.w, "l": m.l, "z": zx(m),
                                                   "f": m.srv_flags} for m in rows]})


@router.post("/history", summary="Last N visits for on-device trend (BCN in body, preferred)")
async def history_post(request: Request, fmt: str = "json", dev: Device = Depends(device_auth),
                       session: Session = Depends(get_session)):
    try:
        b = json.loads(await request.body())
        bcn, n = b["bcn"], int(b.get("n", 4))
    except Exception:
        raise DeviceError(400, "json")
    return _history(session, str(bcn), n, fmt)


@router.get("/history/{bcn}", summary="Same as POST /history; BCN in URL (use only for bring-up)")
def history_get(bcn: str, n: int = 4, fmt: str = "json", dev: Device = Depends(device_auth),
                session: Session = Depends(get_session)):
    return _history(session, bcn, n, fmt)


@router.get("/roster", summary="Camp roster to pre-download to SD")
def roster(facility: int | None = None, off: int = 0, lim: int = 100, fmt: str = "json",
           dev: Device = Depends(device_auth), session: Session = Depends(get_session)):
    fac = facility if facility is not None else dev.facility_id
    lim = max(1, min(lim, 200))
    q = select(Child).where(Child.facility_id == fac)
    total = session.scalar(select(func.count()).select_from(q.subquery()))
    kids = session.scalars(q.order_by(Child.id).offset(max(off, 0)).limit(lim)).all()
    code = {"none": 0, "unknown": 0, "normal": 1, "mam": 2, "sam": 3}

    def row(c):
        d = int(c.dob.strftime("%Y%m%d")) if c.dob else 0
        z = Z_NONE if c.last_z is None else int(round(c.last_z * 100))
        return decrypt(c.bcn_enc), c.sex, d, c.last_w or 0, c.last_l or 0, z, code.get(c.last_status, 0), c.name or ""
    if fmt == "csv":
        return csv_reply([f"{fac or 0},{total},{len(kids)},{off}"] + [",".join(str(v) if i < 7 else _csv_text(v) for i, v in enumerate(row(c))) for c in kids])
    return reply({"fac": fac, "tot": total, "off": off, "c": [dict(zip(("b", "x", "d", "w", "l", "z", "s", "n"), row(c))) for c in kids]})


@router.post("/heartbeat", summary="Battery / queue depth / firmware")
async def heartbeat(request: Request, dev: Device = Depends(device_auth), session: Session = Depends(get_session)):
    try:
        b = json.loads(await request.body())
    except Exception:
        raise DeviceError(400, "json")
    if not isinstance(b, dict):
        raise DeviceError(400, "schema")
    for key, attr in (("bat", "battery_mv"), ("q", "queue_depth")):
        if isinstance(b.get(key), int) and not isinstance(b.get(key), bool):
            setattr(dev, attr, b[key])
    if isinstance(b.get("fw"), str):
        dev.firmware = b["fw"][:12]
    session.commit()
    return reply({"ok": 1, "ts": now()})
