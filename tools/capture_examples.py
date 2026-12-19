#!/usr/bin/env python3
"""Captures REAL raw HTTP/1.1 request/response bytes from a running instance into firmware_kit/examples/.
Usage: python capture_examples.py --host 127.0.0.1 --port 8002 --token TOKEN --dev RA6E201
(Tokens are redacted in the saved files.)"""
import argparse, json, socket, time
from datetime import date, timedelta
from pathlib import Path

ap = argparse.ArgumentParser()
ap.add_argument("--host", default="127.0.0.1"); ap.add_argument("--port", type=int, default=8000)
ap.add_argument("--token", required=True); ap.add_argument("--dev", required=True)
ap.add_argument("--out", default=str(Path(__file__).resolve().parent.parent / "firmware_kit" / "examples"))
a = ap.parse_args()
OUT = Path(a.out); OUT.mkdir(parents=True, exist_ok=True)
n = [0]


def raw(method, path, body=None, token=a.token, name=""):
    data = b"" if body is None else json.dumps(body, separators=(",", ":")).encode()
    lines = [f"{method} {path} HTTP/1.1", f"Host: {a.host}:{a.port}", "Connection: close"]
    if token:
        lines.append(f"Authorization: Bearer {token}")
    if body is not None:
        lines += ["Content-Type: application/json", f"Content-Length: {len(data)}"]
    req = ("\r\n".join(lines) + "\r\n\r\n").encode() + data
    s = socket.create_connection((a.host, a.port), timeout=10)
    s.sendall(req)
    buf = b""
    while True:
        c = s.recv(4096)
        if not c:
            break
        buf += c
    s.close()
    n[0] += 1
    red = lambda b: b.replace(a.token.encode(), b"ndm_EXAMPLE_TOKEN_REDACTED")
    (OUT / f"{n[0]:02d}_{name}.req.http").write_bytes(red(req))
    (OUT / f"{n[0]:02d}_{name}.res.http").write_bytes(buf)
    return buf


import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_who_lut import int_z_x100  # the same integer algorithm the RA6E2 firmware runs
BCN = "EX0000000001"
now = int(time.time())
PROFILE = {"name": "Example Child", "dob": (date.today() - timedelta(days=240)).isoformat()}   # optional fields, sent with the first visit
def rec(seq, w, l, t, z=None, **extra):
    z = int_z_x100(1, l, w) if z is None else z
    return {"seq": seq, "bcn": BCN, "sex": 1, "w": w, "l": l, "mode": 0, "bat": 3870, "z": z, "fl": 0, "t": t, "tq": 2, "m": seq * 1000, "fw": "0.9.1", **extra}

raw("GET", "/api/v1/time", token=None, name="time")
raw("POST", "/api/v1/device/records", {"dev": a.dev, "mn": 3000, "r": [rec(1, 5200, 580, now - 42 * 86400, -40, **PROFILE), rec(2, 5700, 590, now - 21 * 86400)]}, name="batch_post")
raw("POST", "/api/v1/device/records", {"dev": a.dev, "mn": 4000, "r": [rec(3, 6100, 600, now - 3600), rec(2, 5700, 590, now - 21 * 86400), rec(4, 10, 600, now, -32768)]}, name="batch_post_dup_and_reject")
raw("POST", "/api/v1/device/records?fmt=csv", {"dev": a.dev, "mn": 5000, "r": [rec(5, 6150, 601, now - 1800)]}, name="batch_post_csv_ack")
raw("POST", "/api/v1/device/history?fmt=csv", {"bcn": BCN, "n": 4}, name="history_csv")
raw("POST", "/api/v1/device/history", {"bcn": BCN, "n": 2}, name="history_json")
raw("GET", "/api/v1/device/roster?fmt=csv&lim=3", name="roster_csv")
raw("POST", "/api/v1/device/heartbeat", {"bat": 3850, "q": 0, "fw": "0.9.1"}, name="heartbeat")
raw("POST", "/api/v1/device/records", {"dev": a.dev, "r": [rec(9, 6000, 600, now)]}, token="ndm_wrong", name="error_bad_token")
print("captured", n[0], "exchanges into", OUT)
