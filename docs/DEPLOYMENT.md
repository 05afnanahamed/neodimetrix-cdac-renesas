# Deployment guide (two independent instances: ARIES and RA6E2)

**Tested here:** SQLite and PostgreSQL 16 (migrations, seed, 23 tests, simulator), the built web app served by the backend, the Windows-style local run commands (on Linux).
**NOT tested here (no Docker, no cloud account):** the Dockerfile, `docker-compose.yml`, Caddy, Render/Fly/Neon steps below. Treat them as a careful draft and expect small fixes.

## A. Demo on your laptop (recommended for the contest demo)
`setup_all.bat` once, then `run_all.bat` (see README). Use `run_aries.bat lan` / `run_ra6e2.bat lan` so the boards on the same Wi-Fi can reach your PC:
1. Find your PC's IP: `ipconfig` (IPv4, e.g. 192.168.1.20). 2. Allow the port through Windows Firewall (first start shows a prompt: allow on private networks). 3. Firmware base URL: `http://192.168.1.20:8000` (ARIES) or `:8001` (RA6E2). Plain HTTP is enabled in the `.env.*` files for bring-up.
Pros: no TLS problem for the AT modules, no cold starts, works offline at the venue. Cons: the PC must stay on.

## B. Docker Compose on one small VM (production-like, HTTPS) - draft
Requirements: a VM with Docker, two DNS names pointing at it (e.g. `aries.example.com`, `ra6e2.example.com`), ports 80/443 open.
```
cp deploy/compose.env.example .env      # edit passwords, secrets, domains (use 64 random characters for the secrets)
docker compose up -d --build
docker compose logs -f aries
docker compose exec aries python -m scripts.create_admin --email you@example.com --password "A-long-passphrase-1" --role admin
docker compose exec aries python -m scripts.register_device --code ARIES01 --platform aries_v3
```
Each instance has its own database (`nd_aries`, `nd_ra6e2`), secret key and tokens. For a throw-away demo set `SEED_DEMO=true` and `OTP_DEV_ECHO=true` in `.env` (never for real data). Plain HTTP is off (`NDM_ALLOW_PLAIN_HTTP=false`): the app trusts `X-Forwarded-Proto` from Caddy, so **never publish port 8000 of the app containers directly**.
Backups: `docker compose exec aries python -m scripts.backup` (needs `pg_dump`; or use the provider's snapshots). Copy backups off the VM, encrypted.

## C. Free-tier route (Render + Neon) - draft
1. Push the repo to GitHub (keep `web/dist` committed so no Node build is needed).
2. Neon (or Supabase): create two free Postgres databases; copy the connection strings and change the scheme to `postgresql+psycopg://`.
3. Render: New > Web Service > your repo, runtime Python 3.12, **two services** (one per instance):
   - Build command: `pip install -r backend/requirements-prod.txt`
   - Start command: `cd backend && alembic upgrade head && python -m scripts.import_who --auto && uvicorn app.main:app --host 0.0.0.0 --port $PORT --no-server-header --proxy-headers --forwarded-allow-ips='*'`
   - Environment: `NDM_PROJECT_PROFILE`, `NDM_INSTANCE_TITLE`, `NDM_DATABASE_URL`, `NDM_SECRET_KEY` (random), `NDM_ALLOW_PLAIN_HTTP=false`, `NDM_WEB_DIST=../web/dist`, optionally `NDM_OTP_DEV_ECHO=true` for a demo.
4. Create the admin and devices with the Render shell: `cd backend && python -m scripts.create_admin ...`.
Caveats: free web services **sleep when idle**, so the first device request after a pause can take 30-60 s and time out on a tiny firmware: wake the service before the demo or use option A. The free tier file system is temporary: that is why the database must be Postgres. Both free tiers have size/time limits: check the current terms.

## D. Things that must be true in production
- `NDM_ALLOW_PLAIN_HTTP=false`, `NDM_OTP_DEV_ECHO=false`, `NDM_SECRET_KEY` unique per instance and long (it also protects the stored birth-certificate numbers and HMAC secrets: **if you lose or change it, encrypted values cannot be read**).
- Change the demo passwords (`ChangeMe!123`) or do not seed at all.
- One worker process (rate limiter and live-update bus are in-process). To scale out, move them to Redis first.
- Real SMS/OTP provider instead of the OTP stub, before any parent uses it.
- HTTPS compatibility test from both boards (see `DEVICE_INTEGRATION.md`, section 12).
- Regular backups and a restore drill. See `DPDP_CHECKLIST.md`.
