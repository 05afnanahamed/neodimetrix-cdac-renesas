import os, subprocess, sys
from pathlib import Path

BACKEND = Path(__file__).resolve().parent.parent


def _import(env_extra):
    env = {**os.environ, "NDM_ENV_FILE": "none", **env_extra}
    return subprocess.run([sys.executable, "-c", "import app.config"], cwd=BACKEND, env=env, capture_output=True, text=True)


def test_production_refuses_placeholder_secret():
    r = _import({"NDM_ALLOW_PLAIN_HTTP": "false", "NDM_SECRET_KEY": "change-me-aries-instance-secret-0001"})
    assert r.returncode != 0 and "Refusing to start" in r.stderr


def test_production_refuses_short_secret():
    assert _import({"NDM_ALLOW_PLAIN_HTTP": "false", "NDM_SECRET_KEY": "short"}).returncode != 0


def test_production_accepts_real_secret():
    assert _import({"NDM_ALLOW_PLAIN_HTTP": "false", "NDM_SECRET_KEY": "x9Qm2vLr8TzKp4WsNb7YdHc3JfGa6UeA1o"}).returncode == 0


def test_bringup_mode_allows_placeholder():
    assert _import({"NDM_ALLOW_PLAIN_HTTP": "true", "NDM_SECRET_KEY": "change-me-aries-instance-secret-0001"}).returncode == 0
