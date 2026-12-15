#!/usr/bin/env python3
"""Writes docs/postman_collection.json (Postman v2.1) with device + staff requests and basic tests."""
import json
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
ex = lambda n: (ROOT / "docs" / "examples" / n).read_text()
def req(name, method, path, body=None, auth="device", tests=None, query=None):
    r = {"name": name, "request": {"method": method, "header": [], "url": {"raw": "{{baseUrl}}/api/v1" + path, "host": ["{{baseUrl}}"], "path": ["api", "v1"] + path.split("?")[0].strip("/").split("/")}}}
    if "?" in path:
        r["request"]["url"]["query"] = [dict(zip(("key", "value"), kv.split("="))) for kv in path.split("?")[1].split("&")]
    if auth == "device":
        r["request"]["header"].append({"key": "Authorization", "value": "Bearer {{deviceToken}}"})
    elif auth == "staff":
        r["request"]["header"].append({"key": "Authorization", "value": "Bearer {{staffToken}}"})
    if body is not None:
        r["request"]["header"].append({"key": "Content-Type", "value": "application/json"})
        r["request"]["body"] = {"mode": "raw", "raw": body}
    if tests:
        r["event"] = [{"listen": "test", "script": {"type": "text/javascript", "exec": tests}}]
    return r
ok = lambda *lines: list(lines)
dev = [
    req("Time (no auth)", "GET", "/time", auth=None, tests=ok("pm.test('unix seconds', () => pm.expect(pm.response.text()).to.match(/^[0-9]+$/));")),
    req("Batch ingest (ARIES style, z not computed)", "POST", "/device/records", ex("batch_aries.json"), tests=ok("pm.test('200', () => pm.response.to.have.status(200));", "pm.test('per-record acks', () => pm.expect(pm.response.json().r[0]).to.have.property('k'));")),
    req("Batch ingest (RA6E2 style, with device z)", "POST", "/device/records", ex("batch_ra6e2.json"), tests=ok("pm.test('200', () => pm.response.to.have.status(200));")),
    req("Batch ingest, CSV acks", "POST", "/device/records?fmt=csv", ex("batch_aries.json")),
    req("History (CSV, BCN in body)", "POST", "/device/history?fmt=csv", ex("history.json")),
    req("History (JSON)", "POST", "/device/history", ex("history.json")),
    req("Roster (CSV)", "GET", "/device/roster?fmt=csv&lim=10"),
    req("Heartbeat", "POST", "/device/heartbeat", ex("heartbeat.json")),
    req("Bad token (expect 401)", "POST", "/device/records", ex("batch_aries.json"), auth=None, tests=ok("pm.test('401', () => pm.response.to.have.status(401));")),
]
staff = [
    req("Login", "POST", "/auth/login", '{"email":"admin@demo.local","password":"ChangeMe!123"}', auth=None, tests=ok("pm.collectionVariables.set('staffToken', pm.response.json().access_token);")),
    req("KPIs", "GET", "/stats/kpis", auth="staff"), req("Children", "GET", "/children?lim=10", auth="staff"),
    req("Alerts (open)", "GET", "/alerts?status=open", auth="staff"), req("Devices", "GET", "/devices", auth="staff"),
    req("Device QA", "GET", "/qa/device", auth="staff"), req("WHO curves (wfl, boys)", "GET", "/who/curves?indicator=wfl&sex=1", auth="staff"),
]
col = {"info": {"name": "Neo Dimetrix API", "schema": "https://schema.getpostman.com/json/collection/v2.1.0/collection.json",
                "description": "Screening aid, not a diagnosis. Set baseUrl (ARIES: http://127.0.0.1:8000, RA6E2: http://127.0.0.1:8001) and deviceToken."},
       "item": [{"name": "Device API", "item": dev}, {"name": "Staff API", "item": staff}],
       "variable": [{"key": "baseUrl", "value": "http://127.0.0.1:8000"}, {"key": "deviceToken", "value": ""}, {"key": "staffToken", "value": ""}]}
(ROOT / "docs" / "postman_collection.json").write_text(json.dumps(col, indent=2))
print("wrote docs/postman_collection.json,", len(dev) + len(staff), "requests")
