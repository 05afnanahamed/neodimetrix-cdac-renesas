import time
from datetime import date, timedelta
from app.db import SessionLocal
from app.config import settings
from tests.test_all import H, bcn, post, rec, T0


def login(client, email="a@t.l", pw="Pw!12345"):
    r = client.post("/api/v1/auth/login", json={"email": email, "password": pw})
    assert r.status_code == 200, r.text
    return {"Authorization": f"Bearer {r.json()['access_token']}"}


def test_stub_child_completed_later_recomputes(client, dev):
    b = bcn()
    post(client, dev, [rec(7000, b, sex=0, w=6900, l=620)])          # no sex -> no z
    sh = login(client)
    cid = [c for c in client.get("/api/v1/children?lim=200", headers=sh).json()["items"] if c["bcn_masked"].endswith(b[-4:]) and c["is_stub"]][0]["id"]
    d = client.get(f"/api/v1/children/{cid}", headers=sh).json()
    assert d["measurements"][0]["z_srv"] is None and d["measurements"][0]["note"] == "needs_sex"
    dob = (date.today() - timedelta(days=200)).isoformat()
    r = client.patch(f"/api/v1/children/{cid}", json={"sex": 2, "dob": dob, "consent": True, "guardian_name": "G"}, headers=sh)
    assert r.json() == {"ok": 1, "recomputed": 1}
    d = client.get(f"/api/v1/children/{cid}", headers=sh).json()
    m = d["measurements"][0]
    assert m["z_srv"] is not None and m["z_wfa"] is not None and m["z_lhfa"] is not None and d["is_stub"] is False


def test_preregister_and_duplicate(client):
    sh = login(client)
    body = {"bcn": "PRE000000001", "sex": 1, "dob": (date.today() - timedelta(days=90)).isoformat(), "consent": True}
    assert client.post("/api/v1/children", json=body, headers=sh).status_code == 201
    assert client.post("/api/v1/children", json=body, headers=sh).status_code == 409
    assert client.post("/api/v1/children", json={**body, "bcn": "x"}, headers=sh).status_code == 400
    assert client.post("/api/v1/children", json={**body, "bcn": "PRE000000002", "dob": "2999-01-01"}, headers=sh).status_code == 400


def test_notes_curves_facilities(client):
    sh = login(client)
    cid = client.get("/api/v1/children?lim=1", headers=sh).json()["items"][0]["id"]
    assert client.post(f"/api/v1/children/{cid}/notes", json={"text": "Referred to NRC"}, headers=sh).status_code == 201
    assert client.get(f"/api/v1/children/{cid}/notes", headers=sh).json()[0]["text"] == "Referred to NRC"
    for ind in ("wfl", "wfh", "wfa", "lhfa"):
        c = client.get(f"/api/v1/who/curves?indicator={ind}&sex=1", headers=sh).json()
        assert set(c["sd"]) == {"-3", "-2", "-1", "0", "1", "2", "3"} and len(c["x"]) > 20
    assert client.get("/api/v1/who/curves?indicator=nope&sex=1", headers=sh).status_code == 404


def test_exports_and_rbac(client, dev):
    sh = login(client)
    cid = client.get("/api/v1/children?lim=1", headers=sh).json()["items"][0]["id"]
    r = client.get(f"/api/v1/children/{cid}/export.csv", headers=sh)
    assert r.status_code == 200 and "Screening aid" in r.text and r.headers["content-type"].startswith("text/csv")
    r = client.get(f"/api/v1/children/{cid}/report.pdf", headers=sh)
    assert r.status_code == 200 and r.content[:4] == b"%PDF"
    assert client.get("/api/v1/export/children.csv", headers=sh).status_code == 200
    fh = login(client, "f@t.l")
    assert client.get("/api/v1/export/children.csv", headers=fh).status_code == 403   # field worker cannot bulk export
    assert client.get("/api/v1/audit", headers=fh).status_code == 403
    assert client.get("/api/v1/users", headers=fh).status_code == 403
    assert client.get("/api/v1/audit", headers=sh).status_code == 200
    assert client.get("/api/v1/children").status_code == 401


def test_parent_flow_needs_bcn_and_dob_and_otp(client, dev):
    b = bcn()
    post(client, dev, [rec(7100, b, sex=1, w=6500, l=630)])
    sh = login(client)
    cid = [c for c in client.get("/api/v1/children?lim=200", headers=sh).json()["items"] if c["bcn_masked"].endswith(b[-4:])][0]["id"]
    dob = (date.today() - timedelta(days=150)).isoformat()
    client.patch(f"/api/v1/children/{cid}", json={"dob": dob, "consent": True}, headers=sh)
    settings.otp_dev_echo = True
    # wrong DOB: generic answer, no code
    r = client.post("/api/v1/parent/otp", json={"bcn": b, "dob": "2020-01-01"}).json()
    assert r["ok"] == 1 and "dev_code" not in r
    code = client.post("/api/v1/parent/otp", json={"bcn": b, "dob": dob}).json()["dev_code"]
    assert client.post("/api/v1/parent/verify", json={"bcn": b, "dob": dob, "code": "000000"}).status_code == 401
    ok = client.post("/api/v1/parent/verify", json={"bcn": b, "dob": dob, "code": code})
    assert ok.status_code == 200
    ph = {"Authorization": f"Bearer {ok.json()['access_token']}"}
    v = client.get("/api/v1/parent/child", headers=ph).json()
    assert v["status"] in ("on_track", "needs_attention") and "bcn" not in v and len(v["points"]) == 1
    assert client.post("/api/v1/parent/verify", json={"bcn": b, "dob": dob, "code": code}).status_code == 401  # single use
    assert client.get("/api/v1/children", headers=ph).status_code == 403                                      # parent is not staff
    settings.otp_dev_echo = False
    assert "dev_code" not in client.post("/api/v1/parent/otp", json={"bcn": b, "dob": dob}).json()


def test_no_consent_blocks_parent(client, dev):
    b = bcn()
    post(client, dev, [rec(7200, b)])
    r = client.post("/api/v1/parent/otp", json={"bcn": b, "dob": "2026-01-01"})
    assert r.status_code == 200 and "dev_code" not in r.json()


def test_wfh_used_for_toddlers(client, dev):
    b = bcn()
    post(client, dev, [rec(7300, b, sex=1, w=12000, l=870, mode=1)])
    sh = login(client)
    cid = [c for c in client.get("/api/v1/children?lim=200", headers=sh).json()["items"] if c["bcn_masked"].endswith(b[-4:])][0]["id"]
    client.patch(f"/api/v1/children/{cid}", json={"dob": (date.today() - timedelta(days=900)).isoformat()}, headers=sh)
    m = client.get(f"/api/v1/children/{cid}", headers=sh).json()["measurements"][0]
    assert m["indicator"] == "wfh" and m["z_srv"] is not None and -3 < m["z_srv"] < 3


def test_kpis_recent_events(client):
    sh = login(client)
    k = client.get("/api/v1/stats/kpis", headers=sh).json()
    assert {"screenings_today", "open_sam", "open_mam", "devices_online", "avg_sync_lag_s"} <= set(k)
    assert isinstance(client.get("/api/v1/measurements/recent", headers=sh).json(), list)
    from app import events
    v = events.state["v"]; events.bump("x"); assert events.state["v"] == v + 1
