import pytest
from sqlalchemy import select
from app.db import SessionLocal
from app.models import User
from app.security import hash_password
from scripts.set_password import set_password


def test_set_password_changes_login(client):
    with SessionLocal() as s:
        set_password(s, "f@t.l", "A-brand-new-passphrase-1")
    assert client.post("/api/v1/auth/login", json={"email": "f@t.l", "password": "Pw!12345"}).status_code == 401
    assert client.post("/api/v1/auth/login", json={"email": "f@t.l", "password": "A-brand-new-passphrase-1"}).status_code == 200
    with SessionLocal() as s:
        u = s.scalar(select(User).where(User.email == "f@t.l"))
        u.pw_hash = hash_password("Pw!12345")        # restore for the other tests (bypasses the 10-character rule on purpose)
        s.commit()
        with pytest.raises(ValueError):
            set_password(s, "f@t.l", "short")
        with pytest.raises(ValueError):
            set_password(s, "nobody@t.l", "long-enough-password")
