import os, tempfile
_d = tempfile.mkdtemp()
os.environ.update(NDM_ENV_FILE="none.env", NDM_DATABASE_URL=f"sqlite:///{_d}/t.db", NDM_ALLOW_PLAIN_HTTP="true",
                  NDM_PROJECT_PROFILE="ra6e2", NDM_RATE_LIMIT_PER_MIN="1000", NDM_SECRET_KEY="test-secret-key-0123456789abcdef")
import pytest
from fastapi.testclient import TestClient
from app.db import Base, SessionLocal, engine
from app.main import app
from app.api.staff import create_device
from app.clinical.who import tables
from app.models import User
from app.ratelimit import limiter
from app.security import hash_password
from scripts.import_who import AUTO, DATA, import_file


@pytest.fixture(scope="session", autouse=True)
def db():
    Base.metadata.create_all(engine)
    with SessionLocal() as s:
        for ind, sex, fn, sc in AUTO:
            pth = DATA / fn
            if not pth.exists():
                pth = pth.with_suffix('.csv' if pth.suffix == '.xlsx' else '.xlsx')
            import_file(s, ind, sex, pth, sc)
        s.add(User(email="a@t.l", pw_hash=hash_password("Pw!12345"), role="admin"))
        s.add(User(email="f@t.l", pw_hash=hash_password("Pw!12345"), role="field_worker"))
        s.commit()
        tables.load(s)
    yield


@pytest.fixture()
def client():
    limiter.reset()
    return TestClient(app)


@pytest.fixture(scope="session")
def dev():
    with SessionLocal() as s:
        d, tok, sec = create_device(s, "T1", "ra6e2", hmac=True)
        return {"code": "T1", "tok": tok, "sec": sec}
