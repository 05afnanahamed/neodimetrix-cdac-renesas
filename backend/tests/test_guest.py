import pytest
from sqlalchemy import func, select
from app.config import Settings, settings
from app.db import SessionLocal
from app.models import AuditLog
from tests.test_all import bcn, post, rec


@pytest.fixture()
def demo_on():
    settings.public_demo = True
    yield
    settings.public_demo = False


def guest(client):
    r = client.post("/api/v1/auth/guest")
    assert r.status_code == 200, r.text
    return {"Authorization": f"Bearer {r.json()['access_token']}"}


def test_guest_is_off_by_default(client):
    assert client.post("/api/v1/auth/guest").status_code == 404
    info = client.get("/api/v1/public/info").json()
    assert info["demo"] is False and "children" not in info          # no numbers leak when demo mode is off


def test_guest_can_look_but_not_touch(client, dev, demo_on):
    post(client, dev, [rec(9100, bcn(), sex=1, w=6100, l=610)])
    g = guest(client)
    assert client.get("/api/v1/me", headers=g).json()["role"] == "guest"
    for path in ("/stats/kpis", "/children?lim=5", "/alerts?status=open", "/devices", "/qa/device", "/measurements/recent",
                 "/facilities", "/who/curves?indicator=wfl&sex=1"):
        assert client.get("/api/v1" + path, headers=g).status_code == 200, path
    cid = client.get("/api/v1/children?lim=1", headers=g).json()["items"][0]["id"]
    d = client.get(f"/api/v1/children/{cid}", headers=g).json()
    assert "*" in d["bcn"] and d["guardian_contact"] == "" and d["guardian_name"] == ""      # masked, no personal contact
    assert client.get(f"/api/v1/children/{cid}/report.pdf", headers=g).content[:4] == b"%PDF"
    csv = client.get(f"/api/v1/children/{cid}/export.csv", headers=g).text
    assert "Screening aid" in csv and d["bcn"] in csv                                            # CSV uses the masked number too
    # every write / admin endpoint refuses the guest
    refused = [("post", "/children", {"bcn": "GUEST0000001", "sex": 1}), ("patch", f"/children/{cid}", {"sex": 2}),
               ("post", f"/children/{cid}/notes", {"text": "x"}), ("post", f"/children/{cid}/recompute", None),
               ("patch", "/alerts/1", {"status": "resolved"}), ("post", "/devices", {"dev_code": "G1", "platform": "simulator"}),
               ("post", "/devices/1/rotate", None), ("post", "/devices/1/revoke", None), ("get", "/export/children.csv", None),
               ("get", "/audit", None), ("get", "/users", None), ("post", "/users", {"email": "a@b.c", "password": "x" * 12, "role": "admin"})]
    for m, p, body in refused:
        r = getattr(client, m)("/api/v1" + p, headers=g, **({"json": body} if body is not None else {}))
        assert r.status_code == 403, (m, p, r.status_code)
    assert client.get("/api/v1/children").status_code == 401                                      # still needs SOME token


def test_guest_cannot_use_device_api_and_is_not_audited(client, dev, demo_on):
    g = guest(client)
    assert client.post("/api/v1/device/records", content=b"{}", headers=g).status_code == 401    # device tokens only
    with SessionLocal() as s:
        before = s.scalar(select(func.count()).select_from(AuditLog))
    client.get("/api/v1/children?lim=3", headers=g)
    with SessionLocal() as s:
        assert s.scalar(select(func.count()).select_from(AuditLog)) == before


def test_public_info_when_demo_on(client, demo_on):
    info = client.get("/api/v1/public/info").json()
    assert info["demo"] is True and info["children"] >= 1 and info["profile"] == settings.project_profile


def test_database_url_schemes_from_hosting_providers_are_accepted():
    for given in ("postgres://u:p@h/db", "postgresql://u:p@h/db?sslmode=require"):
        assert Settings(_env_file=None, database_url=given).database_url.startswith("postgresql+psycopg://u:p@h/db")
    assert Settings(_env_file=None, database_url="sqlite:///x.db").database_url == "sqlite:///x.db"
