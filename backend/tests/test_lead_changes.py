"""Team-lead change request: device sends name + DOB, history/roster return them, BMI-for-age (BAZ), early-watch flag."""
import random
from datetime import date, timedelta

from app.clinical import who
from app.clinical.lms import y_for_z
from app.db import SessionLocal
from app.models import Alert, Child
from app.security import bcn_hash
from sqlalchemy import select

import itertools

from app.config import settings
from tests.test_all import H, T0, bcn, post, rec as _rec
from tests.test_guest import guest
from tests.test_portal import login
from tests.test_who_parity import BMI, _cases, _z_adj, who_bfa  # noqa: F401  (raw WHO data port lives in the parity module)

_seq = itertools.count(50000)


def rec(_ignored, b, **o):
    """Device seq numbers are unique per device for the whole test session, so give every record a fresh one."""
    return _rec(next(_seq), b, **o)


DOB = (date.today() - timedelta(days=300)).isoformat()


def _child(b):
    with SessionLocal() as s:
        return s.scalar(select(Child).where(Child.bcn_hash == bcn_hash(b)))


# ---- 1. name + DOB from the device ----
def test_device_registers_name_and_dob(client, dev):
    b = bcn()
    r = post(client, dev, [rec(1, b, sex=2, name="Anitha D/O Raman", dob=DOB)])
    assert r.status_code == 200 and r.json()["r"][0]["k"] == 0, r.text
    c = _child(b)
    assert c.name == "Anitha D/O Raman" and c.dob.isoformat() == DOB and c.sex == 2
    assert c.is_stub is False                      # sex + DOB known -> no longer "needs sex / DOB"


def test_bad_name_or_dob_is_rejected_per_record_not_per_batch(client, dev):
    b = bcn()
    recs = [rec(1, b, name="Good Name", dob=DOB),
            rec(2, b, dob="19-02-2026"),                       # wrong format
            rec(3, b, dob="2026-02-30"),                       # impossible date
            rec(4, b, dob=(date.today() + timedelta(days=2)).isoformat()),   # future
            rec(5, b, dob="2001-01-01"),                       # older than 6 years
            rec(6, b, name="Bad,Name"),                        # comma would break the CSV
            rec(7, b, name="x" * 61),
            rec(8, b, name=12)]
    r = post(client, dev, recs).json()["r"]
    assert [x["k"] for x in r] == [0, 2, 2, 2, 2, 2, 2, 2]
    assert [x.get("c") for x in r[1:]] == [1, 1, 2, 2, 1, 1, 1]


def test_portal_values_are_not_overwritten_and_late_dob_recomputes(client, dev):
    b = bcn()
    post(client, dev, [rec(1, b, sex=1)])                       # stub: no DOB, so no WFA/LHFA yet
    assert _child(b).dob is None
    with SessionLocal() as s:
        from app.models import Measurement
        assert s.scalar(select(Measurement.z_wfa).join(Child).where(Child.bcn_hash == bcn_hash(b))) is None
    post(client, dev, [rec(2, b, sex=1, name="First Name", dob=DOB, t=T0 + 5)])
    with SessionLocal() as s:
        ms = s.scalars(select(Measurement).join(Child).where(Child.bcn_hash == bcn_hash(b))).all()
        assert len(ms) == 2 and all(m.z_wfa is not None and m.z_bfa is not None for m in ms)   # visit 1 re-derived too
    other = (date.today() - timedelta(days=400)).isoformat()
    post(client, dev, [rec(3, b, sex=1, name="Other Name", dob=other, t=T0 + 9)])
    c = _child(b)
    assert c.name == "First Name" and c.dob.isoformat() == DOB   # first value kept


def test_retry_with_profile_fields_stays_idempotent(client, dev):
    b = bcn()
    r1 = rec(1, b, name="Retry Kid", dob=DOB)
    assert post(client, dev, [r1]).json()["r"][0]["k"] == 0
    assert post(client, dev, [r1]).json()["r"][0]["k"] == 1     # duplicate, not a conflict


def test_old_records_without_profile_fields_still_work(client, dev):
    assert post(client, dev, [rec(1, bcn())]).json()["r"][0]["k"] == 0


# ---- 2. history + roster return name and dob ----
def test_history_csv_and_json_carry_name_and_dob(client, dev):
    b = bcn()
    post(client, dev, [rec(1, b, sex=1, name="Kumar S/O Raj", dob=DOB)])
    body = f'{{"bcn":"{b}","n":4}}'.encode()
    t = client.post("/api/v1/device/history?fmt=csv", content=body, headers=H(dev)).text.splitlines()
    sex, cnt, dob, name = t[0].split(",", 3)
    assert (sex, cnt, dob, name) == ("1", "1", DOB.replace("-", ""), "Kumar S/O Raj") and len(t) == 2
    j = client.post("/api/v1/device/history", content=body, headers=H(dev)).json()
    assert j["d"] == int(DOB.replace("-", "")) and j["nm"] == "Kumar S/O Raj" and j["n"] == 1
    # unknown child: zeros and an empty name
    nb = f'{{"bcn":"{bcn()}","n":4}}'.encode()
    assert client.post("/api/v1/device/history?fmt=csv", content=nb, headers=H(dev)).text.splitlines() == ["0,0,0,"]


def test_old_history_parser_still_reads_new_header():
    """The C parser reads sex and count and skips the rest of the header line; mimic that."""
    first = "1,4,20260101,Kumar S/O Raj"
    sex, cnt = first.split(",")[:2]
    assert (int(sex), int(cnt)) == (1, 4)


def test_roster_returns_name_last_and_csv_safe(client, dev):
    b = bcn()
    post(client, dev, [rec(1, b, sex=2, name="Roster Kid", dob=DOB)])
    with SessionLocal() as s:
        c = s.scalar(select(Child).where(Child.bcn_hash == bcn_hash(b)))
        c.name = "Portal, Name\nwith comma"          # portal names are free text: must not break a device CSV line
        s.commit()
        fq = "" if c.facility_id is None else f"&facility={c.facility_id}"   # no facility -> the device default (also none)
    t = client.get(f"/api/v1/device/roster?fmt=csv&lim=200{fq}", headers=H(dev)).text.splitlines()
    row = next(l for l in t[1:] if l.startswith(b + ","))
    f = row.split(",")
    assert len(f) == 8 and f[7] == "Portal Name with comma" and f[2] == DOB.replace("-", "")
    j = client.get(f"/api/v1/device/roster?lim=200{fq}", headers=H(dev)).json()
    assert next(x for x in j["c"] if x["b"] == b)["n"] == "Portal, Name\nwith comma"


def test_portal_shows_name_but_not_to_guests(client, dev):
    b = bcn()
    post(client, dev, [rec(1, b, sex=1, name="Visible Kid", dob=DOB)])
    cid = _child(b).id
    h = login(client)
    assert client.get(f"/api/v1/children/{cid}", headers=h).json()["name"] == "Visible Kid"
    assert any(x["name"] == "Visible Kid" for x in client.get("/api/v1/children?q=Visible", headers=h).json()["items"])
    settings.public_demo = True
    try:
        g = guest(client)
        assert client.get(f"/api/v1/children/{cid}", headers=g).json()["name"] == ""
        assert all(x["name"] == "" for x in client.get("/api/v1/children?lim=200", headers=g).json()["items"])
    finally:
        settings.public_demo = False


# ---- 3. BMI-for-age ----
def test_bmi_for_age_matches_who():
    with SessionLocal() as s:
        who.tables.load(s)
        bad = n = 0
        rnd = random.Random(11)
        for sex, age, mode, length_mm, _ in _cases(5000, 5):
            row = BMI[(sex, age)]
            adj = length_mm + (7 if (age < 731 and mode == 1) else -7 if (age >= 731 and mode == 0) else 0)
            w = round(y_for_z(*row, rnd.uniform(-5.5, 5.5)) * (adj / 1000.0) ** 2 * 1000)
            if w <= 0:
                continue
            mine, theirs = who.compute_bfa(s, sex, w, length_mm, mode, age), who_bfa(sex, w / 1000, length_mm / 10, "h" if mode else "l", age)
            n += 1
            bad += abs(round(mine, 2) - round(theirs, 2)) > 0.011
        assert n > 4000 and bad == 0, (n, bad)
        assert who.compute_bfa(s, 0, 6000, 600, 0, 200) is None and who.compute_bfa(s, 1, 6000, 600, 0, None) is None


# ---- 4. early watch ----
def test_watch_flag_between_watch_and_danger_thresholds(client, dev):
    from app.config import settings as S
    from app.clinical.trend import Point, evaluate_trend
    a, d = S.trend_watch_z_drop, S.trend_z_drop
    pt = lambda t, z: Point(t, 8000, 700, z)
    assert evaluate_trend([pt(0, 0.0), pt(86400 * 10, -a + 0.01)])["watch"] is False
    w = evaluate_trend([pt(0, 0.0), pt(86400 * 10, -(a + 0.05))])
    assert w["watch"] is True and w["danger"] is False and w["flags"] == []
    dg = evaluate_trend([pt(0, 0.0), pt(86400 * 10, -(d + 0.05))])
    assert dg["danger"] is True and dg["watch"] is False and "Z_DROP" in dg["flags"]


def test_watch_sets_srv_flag_and_child_watch_without_alert(client, dev):
    from app.flags import FL_WATCH
    from app.models import Measurement
    b = bcn()
    r0, r1 = who.tables.get("wfl", 1, 700), who.tables.get("wfl", 1, 730)
    w0 = round(y_for_z(*r0, -0.2) * 1000)       # z about -0.2 at 70 cm ...
    w1 = round(y_for_z(*r1, -0.9) * 1000)       # ... and about -0.9 at 73 cm: weight went UP, z fell by ~0.7 (>= 0.5, < 1.0)
    assert w1 > w0 + 60                         # more than the 50 g stagnation floor, so no other trend flag fires
    post(client, dev, [rec(1, b, sex=1, w=w0, l=700, t=T0 - 86400 * 20)])
    post(client, dev, [rec(2, b, sex=1, w=w1, l=730, t=T0 - 86400 * 2)])
    with SessionLocal() as s:
        c = s.scalar(select(Child).where(Child.bcn_hash == bcn_hash(b)))
        m = s.scalar(select(Measurement).where(Measurement.child_id == c.id).order_by(Measurement.measured_at_est.desc()))
        assert m.srv_flags & FL_WATCH and m.trend_flags == "" and c.last_watch is True and c.last_trend is False
        assert not s.scalars(select(Alert).where(Alert.child_id == c.id)).all()
