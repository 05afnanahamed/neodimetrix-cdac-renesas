import base64, hashlib, hmac, secrets, time
import jwt
from argon2 import PasswordHasher
from cryptography.fernet import Fernet
from .config import settings

_ph = PasswordHasher()


def hash_password(p: str) -> str:
    return _ph.hash(p)


def verify_password(h: str, p: str) -> bool:
    try:
        return _ph.verify(h, p)
    except Exception:
        return False


def new_token() -> str:
    return "ndm_" + secrets.token_urlsafe(32)


def hash_token(t: str) -> str:
    # tokens are 256-bit random, so a fast hash is appropriate (not a password)
    return hashlib.sha256(t.encode()).hexdigest()


def _fernet() -> Fernet:
    k = base64.urlsafe_b64encode(hashlib.sha256(("enc:" + settings.secret_key).encode()).digest())
    return Fernet(k)


def encrypt(s: str) -> str:
    return _fernet().encrypt(s.encode()).decode()


def decrypt(s: str) -> str:
    return _fernet().decrypt(s.encode()).decode()


def norm_bcn(b: str) -> str:
    return b.strip().upper()


def bcn_hash(b: str) -> str:
    return hmac.new(("bcn:" + settings.secret_key).encode(), norm_bcn(b).encode(), hashlib.sha256).hexdigest()


def mask_bcn(b: str) -> str:
    b = norm_bcn(b)
    return "*" * max(len(b) - 4, 0) + b[-4:]


def ip_hash(ip: str) -> str:
    return hashlib.sha256(("ip:" + settings.secret_key + ip).encode()).hexdigest()[:16]


def verify_sig(secret: str, body: bytes, sig: str) -> bool:
    exp = hmac.new(secret.encode(), body, hashlib.sha256).hexdigest()
    return hmac.compare_digest(exp, (sig or "").strip().lower())


def make_jwt(uid: int, role: str) -> str:
    return jwt.encode({"sub": str(uid), "role": role, "exp": int(time.time()) + settings.jwt_hours * 3600},
                      settings.secret_key, algorithm="HS256")


def decode_jwt(tok: str) -> dict:
    return jwt.decode(tok, settings.secret_key, algorithms=["HS256"])
