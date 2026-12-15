"""Change a password.
  python -m scripts.set_password --email admin@demo.local --password "A-long-new-passphrase"
  python -m scripts.set_password --demo-all "A-long-new-passphrase"     (admin@, doctor@, field@demo.local)"""
import argparse
from sqlalchemy import select
from app.db import SessionLocal
from app.models import User
from app.security import hash_password

DEMO = ("admin@demo.local", "doctor@demo.local", "field@demo.local")


def set_password(session, email, password):
    if len(password) < 10:
        raise ValueError("password must be at least 10 characters")
    u = session.scalar(select(User).where(User.email == email.lower().strip()))
    if not u:
        raise ValueError(f"no such user: {email}")
    u.pw_hash = hash_password(password)
    session.commit()


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--email"); ap.add_argument("--password"); ap.add_argument("--demo-all")
    a = ap.parse_args()
    with SessionLocal() as s:
        if a.demo_all:
            for e in DEMO:
                set_password(s, e, a.demo_all)
                print("updated", e)
        elif a.email and a.password:
            set_password(s, a.email, a.password)
            print("updated", a.email)
        else:
            ap.error("use --email and --password, or --demo-all PASSWORD")
