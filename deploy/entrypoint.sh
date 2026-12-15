#!/bin/sh
set -e
alembic upgrade head
python -m scripts.import_who --auto
if [ "$NDM_SEED_DEMO" = "true" ]; then python -m scripts.seed || true; fi   # synthetic demo data, skipped when data exists
# ONE worker on purpose: the rate limiter and the live-update bus are in-process.
# --proxy-headers: behind Caddy/Render the app sees X-Forwarded-Proto=https (do NOT expose this port directly).
exec uvicorn app.main:app --host 0.0.0.0 --port "${PORT:-8000}" --no-server-header --proxy-headers --forwarded-allow-ips='*'
