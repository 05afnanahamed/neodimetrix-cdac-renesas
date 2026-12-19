import time
from datetime import date
from sqlalchemy import (BigInteger, Boolean, Date, Float, ForeignKey, Index, Integer, String, Text, UniqueConstraint)
from sqlalchemy.orm import Mapped, mapped_column
from .db import Base


def now() -> int:
    return int(time.time())


class Facility(Base):
    __tablename__ = "facilities"
    id: Mapped[int] = mapped_column(primary_key=True)
    name: Mapped[str] = mapped_column(String(120))
    district: Mapped[str] = mapped_column(String(80), default="")
    state: Mapped[str] = mapped_column(String(80), default="")
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)


class User(Base):
    __tablename__ = "users"
    id: Mapped[int] = mapped_column(primary_key=True)
    email: Mapped[str] = mapped_column(String(160), unique=True, index=True)
    pw_hash: Mapped[str] = mapped_column(String(255))
    role: Mapped[str] = mapped_column(String(20))  # admin|clinician|field_worker|parent
    facility_id: Mapped[int | None] = mapped_column(ForeignKey("facilities.id"), nullable=True)
    active: Mapped[bool] = mapped_column(Boolean, default=True)
    locale: Mapped[str] = mapped_column(String(5), default="en")
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)


class Child(Base):
    __tablename__ = "children"
    id: Mapped[int] = mapped_column(primary_key=True)
    bcn_hash: Mapped[str] = mapped_column(String(64), unique=True, index=True)
    bcn_enc: Mapped[str] = mapped_column(Text)
    bcn_last4: Mapped[str] = mapped_column(String(4))
    sex: Mapped[int] = mapped_column(Integer, default=0)  # 0 unknown 1 male 2 female
    dob: Mapped[date | None] = mapped_column(Date, nullable=True)
    gestational_age_weeks: Mapped[int | None] = mapped_column(Integer, nullable=True)
    name: Mapped[str] = mapped_column(String(120), default="")   # child's own name (device keypad or portal)
    guardian_name: Mapped[str] = mapped_column(String(120), default="")
    guardian_contact: Mapped[str] = mapped_column(String(60), default="")
    consent: Mapped[bool] = mapped_column(Boolean, default=False)
    consent_at: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    facility_id: Mapped[int | None] = mapped_column(ForeignKey("facilities.id"), nullable=True, index=True)
    is_stub: Mapped[bool] = mapped_column(Boolean, default=False)
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)
    # denormalised "latest" for fast tables
    last_measurement_id: Mapped[int | None] = mapped_column(Integer, nullable=True)
    last_measured_at: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    last_w: Mapped[int | None] = mapped_column(Integer, nullable=True)
    last_l: Mapped[int | None] = mapped_column(Integer, nullable=True)
    last_z: Mapped[float | None] = mapped_column(Float, nullable=True)
    last_status: Mapped[str] = mapped_column(String(10), default="none")  # none|normal|mam|sam|unknown
    last_trend: Mapped[bool] = mapped_column(Boolean, default=False)
    last_watch: Mapped[bool] = mapped_column(Boolean, default=False)  # early-watch (small z drop), not an alert


class UserChild(Base):
    __tablename__ = "user_children"
    id: Mapped[int] = mapped_column(primary_key=True)
    user_id: Mapped[int] = mapped_column(ForeignKey("users.id"), index=True)
    child_id: Mapped[int] = mapped_column(ForeignKey("children.id"), index=True)


class Device(Base):
    __tablename__ = "devices"
    id: Mapped[int] = mapped_column(primary_key=True)
    dev_code: Mapped[str] = mapped_column(String(24), unique=True)
    platform: Mapped[str] = mapped_column(String(20))  # aries_v3|ra6e2|simulator
    token_hash: Mapped[str] = mapped_column(String(64), index=True)
    hmac_secret_enc: Mapped[str | None] = mapped_column(Text, nullable=True)
    hmac_required: Mapped[bool] = mapped_column(Boolean, default=False)
    status: Mapped[str] = mapped_column(String(10), default="active")  # active|revoked
    facility_id: Mapped[int | None] = mapped_column(ForeignKey("facilities.id"), nullable=True)
    last_seen: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    battery_mv: Mapped[int | None] = mapped_column(Integer, nullable=True)
    queue_depth: Mapped[int | None] = mapped_column(Integer, nullable=True)
    firmware: Mapped[str] = mapped_column(String(16), default="")
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)


class SyncBatch(Base):
    __tablename__ = "sync_batches"
    id: Mapped[int] = mapped_column(primary_key=True)
    device_id: Mapped[int] = mapped_column(ForeignKey("devices.id"))
    received_at: Mapped[int] = mapped_column(BigInteger)
    n_records: Mapped[int] = mapped_column(Integer, default=0)
    n_ok: Mapped[int] = mapped_column(Integer, default=0)
    n_dup: Mapped[int] = mapped_column(Integer, default=0)
    n_rej: Mapped[int] = mapped_column(Integer, default=0)
    bytes: Mapped[int] = mapped_column(Integer, default=0)
    ip_hash: Mapped[str] = mapped_column(String(16), default="")
    __table_args__ = (Index("ix_batch_dev_time", "device_id", "received_at"),)


class Measurement(Base):
    __tablename__ = "measurements"
    id: Mapped[int] = mapped_column(primary_key=True)
    uid: Mapped[str] = mapped_column(String(40), unique=True, index=True)
    child_id: Mapped[int] = mapped_column(ForeignKey("children.id"))
    device_id: Mapped[int] = mapped_column(ForeignKey("devices.id"))
    batch_id: Mapped[int | None] = mapped_column(ForeignKey("sync_batches.id"), nullable=True)
    seq: Mapped[int] = mapped_column(BigInteger)
    ep: Mapped[int] = mapped_column(Integer, default=0)
    payload_hash: Mapped[str] = mapped_column(String(64))
    # raw device values
    sex_rec: Mapped[int] = mapped_column(Integer, default=0)
    w: Mapped[int] = mapped_column(Integer)
    l: Mapped[int] = mapped_column(Integer)
    mode: Mapped[int] = mapped_column(Integer, default=0)
    tmp: Mapped[int | None] = mapped_column(Integer, nullable=True)
    bat: Mapped[int] = mapped_column(Integer, default=0)
    z_dev: Mapped[int] = mapped_column(Integer, default=-32768)
    fl_dev: Mapped[int] = mapped_column(Integer, default=0)
    t_dev: Mapped[int] = mapped_column(BigInteger, default=0)
    tq: Mapped[int] = mapped_column(Integer, default=0)
    m: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    fw: Mapped[str] = mapped_column(String(16), default="")
    # server side
    received_at: Mapped[int] = mapped_column(BigInteger)
    measured_at_est: Mapped[int] = mapped_column(BigInteger)
    time_estimated: Mapped[bool] = mapped_column(Boolean, default=False)
    age_days: Mapped[int | None] = mapped_column(Integer, nullable=True)
    corrected_age_days: Mapped[int | None] = mapped_column(Integer, nullable=True)
    indicator: Mapped[str | None] = mapped_column(String(8), nullable=True)
    z_srv: Mapped[float | None] = mapped_column(Float, nullable=True)
    z_wfa: Mapped[float | None] = mapped_column(Float, nullable=True)
    z_lhfa: Mapped[float | None] = mapped_column(Float, nullable=True)
    z_bfa: Mapped[float | None] = mapped_column(Float, nullable=True)   # BMI-for-age (BAZ)
    z_note: Mapped[str] = mapped_column(String(24), default="")
    status: Mapped[str] = mapped_column(String(10), default="unknown")
    srv_flags: Mapped[int] = mapped_column(Integer, default=0)
    trend_flags: Mapped[str] = mapped_column(String(120), default="")
    plaus_flags: Mapped[str] = mapped_column(String(120), default="")
    device_mismatch: Mapped[bool] = mapped_column(Boolean, default=False)
    who_ref: Mapped[str] = mapped_column(String(24), default="")
    __table_args__ = (
        Index("ix_meas_child_time", "child_id", "measured_at_est"),
        Index("ix_meas_dev_recv", "device_id", "received_at"),
        Index("ix_meas_mismatch", "device_mismatch"),
    )


class Alert(Base):
    __tablename__ = "alerts"
    id: Mapped[int] = mapped_column(primary_key=True)
    child_id: Mapped[int] = mapped_column(ForeignKey("children.id"), index=True)
    measurement_id: Mapped[int | None] = mapped_column(ForeignKey("measurements.id"), nullable=True)
    type: Mapped[str] = mapped_column(String(10))  # SAM|MAM|TREND
    severity: Mapped[str] = mapped_column(String(8))
    status: Mapped[str] = mapped_column(String(14), default="open")  # open|acknowledged|resolved
    assignee_id: Mapped[int | None] = mapped_column(ForeignKey("users.id"), nullable=True)
    notes: Mapped[str] = mapped_column(Text, default="")
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)
    resolved_at: Mapped[int | None] = mapped_column(BigInteger, nullable=True)
    __table_args__ = (Index("ix_alert_status", "status"), Index("ix_alert_child_type", "child_id", "type", "status"))


class FollowupNote(Base):
    __tablename__ = "followup_notes"
    id: Mapped[int] = mapped_column(primary_key=True)
    child_id: Mapped[int] = mapped_column(ForeignKey("children.id"), index=True)
    author_id: Mapped[int] = mapped_column(ForeignKey("users.id"))
    text: Mapped[str] = mapped_column(Text)
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)


class WhoLms(Base):
    __tablename__ = "who_lms"
    id: Mapped[int] = mapped_column(primary_key=True)
    indicator: Mapped[str] = mapped_column(String(8))  # wfl|wfh|wfa|lhfa
    sex: Mapped[int] = mapped_column(Integer)
    x: Mapped[int] = mapped_column(Integer)  # mm for length/height, days for age
    L: Mapped[float] = mapped_column(Float)
    M: Mapped[float] = mapped_column(Float)
    S: Mapped[float] = mapped_column(Float)
    source_file: Mapped[str] = mapped_column(String(120), default="")
    __table_args__ = (UniqueConstraint("indicator", "sex", "x", name="uq_who_key"),)


class AuditLog(Base):
    __tablename__ = "audit_log"
    id: Mapped[int] = mapped_column(primary_key=True)
    actor: Mapped[str] = mapped_column(String(60))
    action: Mapped[str] = mapped_column(String(40))
    entity: Mapped[str] = mapped_column(String(30), default="")
    entity_id: Mapped[str] = mapped_column(String(40), default="")
    ts: Mapped[int] = mapped_column(BigInteger, default=now)
    ip_hash: Mapped[str] = mapped_column(String(16), default="")


class OtpCode(Base):
    __tablename__ = "otp_codes"
    id: Mapped[int] = mapped_column(primary_key=True)
    child_id: Mapped[int] = mapped_column(ForeignKey("children.id"), index=True)
    code_hash: Mapped[str] = mapped_column(String(64))
    expires_at: Mapped[int] = mapped_column(BigInteger)
    attempts: Mapped[int] = mapped_column(Integer, default=0)
    used: Mapped[bool] = mapped_column(Boolean, default=False)
    created_at: Mapped[int] = mapped_column(BigInteger, default=now)
