"""Seed SYNTHETIC data only: facility, users, devices, 30 children with histories.
Weights are derived from the imported WHO LMS tables (never hand-typed).
  python -m scripts.seed"""
import math, os, random
from datetime import datetime, timedelta, timezone
from pathlib import Path
from sqlalchemy import select
from app.api.staff import create_device
from app.clinical import who
from app.config import settings
from app.db import Base, SessionLocal, engine
from app.models import Child, Facility, User, WhoLms, now
from app.security import bcn_hash, encrypt, hash_password
from app.services.ingest import _ages, process_batch

rnd = random.Random(42)
PW = os.environ.get("NDM_DEMO_PASSWORD", "ChangeMe!123")  # set NDM_DEMO_PASSWORD on any public deployment


def zs_for(kind, n):
    if kind == "normal":
        b = rnd.uniform(-1.0, 1.0); return [b + rnd.gauss(0, .2) for _ in range(n)]
    if kind == "mam":
        b = rnd.uniform(-2.7, -2.1); return [b + rnd.gauss(0, .12) for _ in range(n)]
    if kind == "sam":
        b = rnd.uniform(-4.0, -3.3); return [b + rnd.gauss(0, .12) for _ in range(n)]
    if kind == "recovering":
        return [-3.6 + i * (1.0 / (n - 1)) for i in range(n)]
    return [-0.4 + i * (-1.5 / (n - 1)) + rnd.gauss(0, .05) for i in range(n)]  # trending


def main():
    Base.metadata.create_all(engine)
    with SessionLocal() as s:
        if not s.scalar(select(WhoLms.id).limit(1)):
            raise SystemExit("WHO tables not imported. Run: python -m scripts.import_who --auto")
        if s.scalar(select(Child.id).limit(1)):
            raise SystemExit("Database already has children; delete the .db file to reseed.")
        fac = Facility(name="Demo PHC (synthetic)", district="Demo", state="TN")
        s.add(fac); s.commit()
        for email, role in (("admin@demo.local", "admin"), ("doctor@demo.local", "clinician"), ("field@demo.local", "field_worker")):
            s.add(User(email=email, pw_hash=hash_password(PW), role=role, facility_id=fac.id))
        s.commit()
        plat = settings.project_profile
        d_real, tok_real, _ = create_device(s, "ARIES01" if plat == "aries_v3" else "RA6E201", plat, fac.id)
        d_sim, tok_sim, _ = create_device(s, "SIM01", "simulator", fac.id)
        kinds = ["normal"] * 13 + ["mam"] * 6 + ["sam"] * 5 + ["trending"] * 5 + ["recovering"]
        rnd.shuffle(kinds)
        for j in (7, 22):
            kinds[j] = "normal"
        seq = 1
        for i, kind in enumerate(kinds):
            sex = 1 + i % 2
            n = rnd.choice([5, 6]) if kind != "trending" else 5
            gap = rnd.randint(18, 24)
            last_visit = now() - rnd.randint(0, 2) * 86400 - rnd.randint(0, 6) * 3600
            old = i in (7, 22)  # two toddlers (>=24 months) measured standing: exercises weight-for-height
            age_last = rnd.randint(800, 900) if old else rnd.randint(120, 480)
            bcn = f"SYN{100000001 + i}"
            ch = Child(bcn_hash=bcn_hash(bcn), bcn_enc=encrypt(bcn), bcn_last4=bcn[-4:], sex=sex,
                       dob=(datetime.fromtimestamp(last_visit, timezone.utc) - timedelta(days=age_last)).date(),
                       guardian_name=f"Guardian {i + 1:02d}", guardian_contact="0000000000", consent=True,
                       consent_at=now(), facility_id=fac.id, is_stub=False,
                       gestational_age_weeks=34 if i % 11 == 0 else None)
            s.add(ch); s.commit()
            len_z = rnd.uniform(-1.2, 1.0) if kind != "sam" else rnd.uniform(-2.5, -0.5)  # stunting-ish for SAM kids
            recs = []
            zt = zs_for(kind, n)
            for v in range(n):
                back = (n - 1 - v) * gap
                t = last_visit - back * 86400
                age = age_last - back
                L = int(round(who.length_for_z(s, sex, age, len_z + rnd.gauss(0, .1))))
                mode = 1 if age >= 730 else 0
                _, corr = _ages(ch, t)
                w = int(round(who.weight_for_z_aged(s, sex, L, mode, corr, zt[v]) / 10) * 10)
                zr = who.compute_wfl(s, sex, L, w, mode, None if corr is None else corr / 30.4375)
                zdev = -32768
                if plat == "ra6e2" and zr.z is not None:
                    zdev = int(round(zr.z * 100)) + rnd.choice([-2, -1, 0, 1, 2])
                    if i in (3, 17) and v == n - 1:
                        zdev += 25  # deliberate firmware mismatch for the Device QA demo
                recs.append((t, {"seq": seq, "bcn": bcn, "sex": sex, "w": w, "l": L, "mode": mode, "bat": 3900 - 20 * v,
                                 "z": zdev, "fl": 0, "t": t, "tq": 2, "m": 1000 * v, "fw": "seed1"}))
                seq += 1
            for t, r in recs:
                process_batch(s, d_sim if plat != "ra6e2" or i % 2 else d_real, {"r": [r]}, 0, "seed", received_at=t + 60)
        demo = s.scalar(select(Child).order_by(Child.id).limit(1))
        tf = Path(f"seed_tokens_{plat}.txt")
        tf.write_text(f"instance={settings.instance_title}\nparent demo login (open /parent): BCN=SYN100000001  DOB={demo.dob}\n{d_real.dev_code} ({plat}) token={tok_real}\nSIM01 (simulator) token={tok_sim}\n"
                      f"staff logins (password {PW}): admin@demo.local, doctor@demo.local, field@demo.local\n")
        print(tf.read_text())
        print(f"Seeded 30 synthetic children. Tokens saved in {tf} (keep private).")


if __name__ == "__main__":
    main()
