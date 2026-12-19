import os
from pydantic import field_validator
from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(
        env_file=os.environ.get("NDM_ENV_FILE", ".env"), env_prefix="NDM_", extra="ignore"
    )
    # --- instance ---
    project_profile: str = "aries_v3"  # aries_v3 | ra6e2
    instance_title: str = "Neo Dimetrix"
    database_url: str = "sqlite:///./neodim_dev.db"
    secret_key: str = "dev-only-change-me-please-32chars-min"
    allow_plain_http: bool = False  # bring-up only; keep false in production
    jwt_hours: int = 8
    public_demo: bool = False   # DEMO ONLY: adds a no-password, READ-ONLY guest login. Never enable with real children's data.
    otp_dev_echo: bool = False  # dev only: returns the OTP in the API response (no SMS provider yet)
    otp_ttl_s: int = 300
    login_fail_per_min: int = 10
    web_dist: str = "../web/dist"
    tz_offset_min: int = 330  # IST, for "today" KPI
    cors_origins: str = "http://localhost:5173,http://127.0.0.1:5173"
    # --- device API limits ---
    max_batch: int = 20
    max_body_bytes: int = 16384
    rate_limit_per_min: int = 60
    auth_fail_per_min: int = 10
    allow_query_token: bool = False   # accept ?token=<device token> when no Authorization header (DA16600 demo only; token leaks into URLs/logs)
    # --- hard reject limits (physically impossible) ---
    hard_w_min_g: int = 300
    hard_w_max_g: int = 30000
    hard_l_min_mm: int = 300
    hard_l_max_mm: int = 1300
    # --- soft plausibility (accepted but flagged) ---
    soft_w_min_g: int = 1000
    soft_w_max_g: int = 20000
    soft_l_min_mm: int = 450
    soft_l_max_mm: int = 1100
    plaus_jump_pct: float = 30.0
    plaus_jump_days: float = 14.0
    plaus_length_shrink_mm: int = 20
    plaus_dup_minutes: int = 10
    # --- clinical thresholds (config, not hardcoded) ---
    sam_z: float = -3.0   # z < sam_z  -> SAM
    mam_z: float = -2.0   # sam_z <= z < mam_z -> MAM
    mismatch_z: float = 0.10
    preterm_ga_cutoff_weeks: int = 37
    # --- trend engine: ALL NEED CLINICAL VALIDATION ---
    trend_z_drop: float = 1.0
    trend_watch_z_drop: float = 0.5   # early "watch": z fell by this much since the last visit but less than trend_z_drop
    trend_weight_loss_pct: float = 2.0
    trend_stagnation_days: int = 14
    trend_stagnation_min_gain_g: int = 50
    trend_proj_points: int = 5
    trend_proj_min_points: int = 3
    trend_proj_min_span_days: int = 7
    trend_proj_horizon_days: int = 30

    @field_validator("database_url")
    @classmethod
    def _norm_db_url(cls, v: str) -> str:
        # Render and Neon hand out postgres:// or postgresql:// URLs; this app uses the psycopg 3 driver
        for p in ("postgres://", "postgresql://"):
            if v.startswith(p):
                return "postgresql+psycopg://" + v[len(p):]
        return v


settings = Settings()


# --- production guard: this repository is public, so its placeholder keys are public knowledge ---
_PLACEHOLDERS = ("change-me", "dev-only")
if not settings.allow_plain_http and (len(settings.secret_key) < 32 or any(p in settings.secret_key for p in _PLACEHOLDERS)):
    raise RuntimeError(
        "Refusing to start: NDM_ALLOW_PLAIN_HTTP is false (production mode) but NDM_SECRET_KEY is missing, short or a "
        "placeholder. Set a unique random value of 32+ characters in the environment (never commit it)."
    )
