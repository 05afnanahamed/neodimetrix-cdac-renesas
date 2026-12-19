"""?token= device auth is opt-in (DA16600 AT+NWHTC cannot send headers); the header route always works."""
import json

from app.config import settings

from tests.test_all import H, bcn, rec


def _body(dev, seq):
    return json.dumps({"dev": dev["code"], "mn": 100000, "r": [rec(seq + 70000, bcn())]}).encode()


def _post_q(client, dev, seq, header=False):
    body = _body(dev, seq)
    h = {"Content-Type": "application/json"}
    if header:
        h = {k: v for k, v in H(dev).items()}
    return client.post(f"/api/v1/device/records?token={dev['tok']}", content=body, headers=h)


def test_query_token_rejected_by_default(client, dev):
    assert settings.allow_query_token is False
    assert _post_q(client, dev, 1).status_code == 401


def test_query_token_accepted_when_enabled_and_header_still_works(client, dev):
    settings.allow_query_token = True
    try:
        r = _post_q(client, dev, 2)
        assert r.status_code == 200 and r.json()["r"][0]["k"] == 0, r.text
        assert _post_q(client, dev, 3, header=True).status_code == 200          # header wins / still fine
        bad = client.post("/api/v1/device/records?token=wrong", content=_body(dev, 4), headers={"Content-Type": "application/json"})
        assert bad.status_code == 401
    finally:
        settings.allow_query_token = False


def test_query_token_only_works_for_uploading_records(client, dev):
    settings.allow_query_token = True
    try:
        for path in ("/api/v1/device/roster?fmt=csv&lim=5", "/api/v1/device/heartbeat"):
            sep = "&" if "?" in path else "?"
            r = client.get(f"{path}{sep}token={dev['tok']}") if "roster" in path else client.post(f"{path}{sep}token={dev['tok']}", content=b"{}")
            assert r.status_code == 401, (path, r.status_code)
        body = json.dumps({"bcn": "XX0000000001", "n": 2}).encode()
        assert client.post(f"/api/v1/device/history?token={dev['tok']}", content=body).status_code == 401
    finally:
        settings.allow_query_token = False


def test_access_log_redacts_token():
    import logging
    from app.main import RedactToken
    rec = logging.LogRecord("uvicorn.access", 20, "", 0, '%s - "%s %s HTTP/%s" %d',
                            ("1.2.3.4:1", "POST", "/api/v1/device/records?token=SECRET123&x=1", "1.1", 200), None)
    assert RedactToken().filter(rec)
    out = rec.getMessage()
    assert "SECRET123" not in out and "token=***" in out and "x=1" in out
