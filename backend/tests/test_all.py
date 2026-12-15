import hashlib, hmac, json, time
from app.clinical import lms
from app.clinical.who import tables
from app.clinical.trend import Point, evaluate_trend
from app.db import SessionLocal

_n = [0]
T0 = int(time.time()) - 600


def bcn():
    _n[0] += 1
    return f"TST{_n[0]:08d}"


def H(dev, body=None, sign=False):
    h = {"Authorization": f"Bearer {dev['tok']}", "Content-Type": "application/json"}
    if sign:
        h["X-Sig"] = hmac.new(dev["sec"].encode(), body, hashlib.sha256).hexdigest()
    return h


def post(client, dev, recs, sign=True, **kw):
    body = json.dumps({"dev": dev["code"], "mn": 100000, "r": recs}).encode()
    return client.post("/api/v1/device/records", content=body, headers=H(dev, body, sign), **kw)


def rec(seq, b, **o):
    r = dict(seq=seq, bcn=b, sex=1, w=6000, l=600, mode=0, bat=3800, z=-32768, fl=0, t=T0, tq=2, m=90000, fw="t1")
    r.update(o)
    return r


# ---- WHO maths / tables ----
def test_median_is_zero_and_cutoffs():
    for L, M, S in [(-0.35, 6.0, 0.08), (0.0, 7.0, 0.1), (1.2, 5.0, 0.07)]:
        assert abs(lms.z_who(M, L, M, S)) < 1e-9
        for z in (-2, -1, 1, 2):
            assert abs(lms.z_who(lms.cutoff(L, M, S, z), L, M, S) - z) < 1e-9


def test_tail_adjustment_continuous_and_invertible():
    L, M, S = -0.35, 6.0, 0.08
    y3 = lms.cutoff(L, M, S, -3)
    assert abs(lms.z_who(y3 * 0.9999, L, M, S) + 3) < 0.01
    for z in (-4.2, -3.5, 3.4, 4.0):
        assert abs(lms.z_who(lms.y_for_z(L, M, S, z), L, M, S) - z) < 1e-9


def test_who_tables_loaded_and_self_consistent():
    with SessionLocal() as s:
        tables.load(s)
    for sex in (1, 2):
        lo, hi = tables.bounds("wfl", sex)
        assert (lo, hi) == (450, 1100)
        for x in (450, 600, 850, 1100):
            L, M, S = tables.get("wfl", sex, x)
            assert M > 0 and S > 0


# ---- trend ----
def test_trend_flags():
    day = 86400
    pts = [Point(i * 21 * day, 6000, 600, z) for i, z in enumerate([-0.4, -0.8, -1.2, -1.6, -1.9])]
    r = evaluate_trend(pts)
    assert "PROJ_MAM" in r["flags"] and r["danger"]
    assert "WEIGHT_LOSS" in evaluate_trend([Point(0, 6000, 600, 0), Point(21 * day, 5500, 600, 0)])["flags"]
    assert not evaluate_trend([Point(0, 6000, 600, 0), Point(21 * day, 6500, 610, 0.1)])["danger"]


# ---- device API ----
def test_auth_and_time(client, dev):
    assert client.get("/api/v1/time").text.isdigit()
    r = client.post("/api/v1/device/records", content=b"{}", headers={"Authorization": "Bearer nope"})
    assert r.status_code == 401 and r.json() == {"ok": 0, "e": "auth"}
    assert r.headers["connection"] == "close"


def test_ingest_idempotent_and_conflict(client, dev):
    b = bcn()
    r = post(client, dev, [rec(1000, b), rec(1001, b, t=T0 + 30)])
    j = r.json()
    assert r.status_code == 200 and j["ok"] == 1 and [x["k"] for x in j["r"]] == [0, 0] and len(r.content) < 1024
    assert "content-length" in r.headers and "transfer-encoding" not in r.headers
    assert [x["k"] for x in post(client, dev, [rec(1000, b)]).json()["r"]] == [1]  # duplicate
    x = post(client, dev, [rec(1000, b, w=7000)]).json()["r"][0]  # same uid, different payload
    assert x["k"] == 2 and x["c"] == 4


def test_bad_records_rejected_with_reason(client, dev):
    b = bcn()
    j = post(client, dev, [rec(1100, b, w=10), rec(1101, "x"), rec(1102, b, w="6000"), rec(1103, b, w=6.5), {"foo": 1}]).json()
    assert [(x["k"], x.get("c")) for x in j["r"]] == [(2, 2), (2, 5), (2, 1), (2, 1), (2, 1)]


def test_malformed_and_limits(client, dev):
    h = H(dev, b"zzz", True)
    assert client.post("/api/v1/device/records", content=b"zzz", headers=h).status_code == 400
    assert post(client, dev, [rec(2000 + i, bcn()) for i in range(21)]).status_code == 413
    assert client.post("/api/v1/device/records", content=b"x" * 20000, headers=H(dev, b"x" * 20000, True)).status_code == 413
    assert client.post("/api/v1/device/records", content=b'{"dev":"T1","r":[]}', headers=H(dev, b'{"dev":"T1","r":[]}', True)).status_code == 400


def test_hmac_optional_vs_required(client, dev):
    body = json.dumps({"dev": "T1", "r": [rec(3000, bcn())]}).encode()
    # optional HMAC: unsigned accepted, wrongly signed rejected
    assert client.post("/api/v1/device/records", content=body, headers=H(dev, body, False)).status_code == 200
    bad = dict(H(dev, body, False), **{"X-Sig": "00" * 32})
    r = client.post("/api/v1/device/records", content=body, headers=bad)
    assert r.status_code == 401 and r.json()["e"] == "sig"
    from app.api.staff import create_device
    with SessionLocal() as s:
        d, tok, sec = create_device(s, "T2", "ra6e2", hmac_required=True)
    d2 = {"code": "T2", "tok": tok, "sec": sec}
    b2 = json.dumps({"dev": "T2", "r": [rec(1, bcn())]}).encode()
    assert client.post("/api/v1/device/records", content=b2, headers=H(d2, b2, False)).status_code == 401
    assert client.post("/api/v1/device/records", content=b2, headers=H(d2, b2, True)).status_code == 200


def test_stub_child_zscore_and_flags(client, dev):
    b = bcn()
    # SAM-range weight for 600 mm, boy; sex known => z computed server-side
    post(client, dev, [rec(4000, b, w=4200, l=600, z=-350)])
    h = client.post("/api/v1/device/history", json={"bcn": b, "n": 3}, headers=H(dev)).json()
    assert h["n"] == 1 and h["x"] == 1 and h["h"][0]["z"] < -300 and h["h"][0]["f"] & 1


def test_unknown_sex_no_guess(client, dev):
    b = bcn()
    post(client, dev, [rec(4100, b, sex=0)])
    h = client.post("/api/v1/device/history", json={"bcn": b}, headers=H(dev)).json()
    assert h["h"][0]["z"] == -32768 and h["h"][0]["f"] & 32


def test_device_mismatch_flag(client, dev):
    b = bcn()
    post(client, dev, [rec(4200, b, w=6900, l=620, z=500)])
    from app.models import Measurement
    from sqlalchemy import select
    with SessionLocal() as s:
        m = s.scalar(select(Measurement).where(Measurement.uid == "T1-4200"))
        assert m.device_mismatch and abs(m.z_srv * 100 - 500) > 10


def test_time_reconstruction_and_csv(client, dev):
    b = bcn()
    r = post(client, dev, [rec(4300, b, t=0, tq=0, m=40000)], params={"fmt": "csv"})
    assert r.text.strip() == "0,0"
    from app.models import Measurement
    from sqlalchemy import select
    with SessionLocal() as s:
        m = s.scalar(select(Measurement).where(Measurement.uid == "T1-4300"))
        assert m.time_estimated and abs(m.received_at - 60 - m.measured_at_est) <= 1
    c = client.get(f"/api/v1/device/history/{b}", params={"fmt": "csv"}, headers=H(dev))
    assert len(c.text.strip().splitlines()) == 2 and c.headers["content-type"].startswith("text/plain")


def test_roster_and_heartbeat(client, dev):
    assert client.post("/api/v1/device/heartbeat", json={"bat": 3700, "q": 3, "fw": "1.0"}, headers=H(dev)).json()["ok"] == 1
    assert client.get("/api/v1/device/roster", headers=H(dev)).status_code == 200


def test_platform_gate_and_staff_rbac(client):
    from app.api.staff import create_device
    with SessionLocal() as s:
        try:
            create_device(s, "WRONG", "aries_v3")
            assert False
        except ValueError:
            pass
    tok = client.post("/api/v1/auth/login", json={"email": "f@t.l", "password": "Pw!12345"}).json()["access_token"]
    assert client.get("/api/v1/children", headers={"Authorization": f"Bearer {tok}"}).status_code == 200
    assert client.post("/api/v1/devices", json={"dev_code": "X", "platform": "ra6e2"}, headers={"Authorization": f"Bearer {tok}"}).status_code == 403
    assert client.post("/api/v1/auth/login", json={"email": "f@t.l", "password": "bad"}).status_code == 401
