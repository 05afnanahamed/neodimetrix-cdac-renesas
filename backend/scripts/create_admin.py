"""python -m scripts.create_admin --email you@x.com --password Strong!Pass1 [--role admin]"""
import argparse
from app.db import Base, SessionLocal, engine
from app.models import User
from app.security import hash_password

ap = argparse.ArgumentParser()
ap.add_argument("--email", required=True); ap.add_argument("--password", required=True)
ap.add_argument("--role", default="admin")
a = ap.parse_args()
Base.metadata.create_all(engine)
with SessionLocal() as s:
    s.add(User(email=a.email.lower(), pw_hash=hash_password(a.password), role=a.role))
    s.commit()
    print("created", a.email, a.role)
