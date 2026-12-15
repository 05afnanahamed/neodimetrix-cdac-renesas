"""python -m scripts.register_device --code ARIES01 --platform aries_v3 [--hmac]"""
import argparse
from app.db import SessionLocal
from app.api.staff import create_device

ap = argparse.ArgumentParser()
ap.add_argument("--code", required=True); ap.add_argument("--platform", required=True)
ap.add_argument("--facility", type=int); ap.add_argument("--hmac", action="store_true")
a = ap.parse_args()
with SessionLocal() as s:
    d, tok, sec = create_device(s, a.code, a.platform, a.facility, a.hmac)
    print(f"device {d.dev_code} ({d.platform}) created\nTOKEN (shown once): {tok}")
    if sec:
        print(f"HMAC SECRET (shown once): {sec}")
