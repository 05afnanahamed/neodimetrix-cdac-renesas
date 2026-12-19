# Neo Dimetrix: software platform

Offline-first infant growth screening: **one codebase, deployed as two independent instances** (C-DAC ARIES v3 and Renesas RA6E2 submissions). Each instance has its own `.env.*`, database, device tokens and demo data. *Screening aid, not a diagnosis. Trend thresholds need clinical validation.*

## Quick start (Windows, Anaconda Prompt)
```
conda create -n neodim python=3.12 -y
conda activate neodim
cd /d D:\neo-dimetrix            (the folder that contains setup_all.bat)
setup_all.bat                    (once: installs packages, creates + seeds both databases)
run_all.bat                      (starts both servers in two windows and runs the device-simulator checks)
```
Open **http://127.0.0.1:8000** (ARIES) and **http://127.0.0.1:8001** (RA6E2). Staff login `admin@demo.local` / `ChangeMe!123` (also `doctor@demo.local`, `field@demo.local`). Parent view: `/parent` (the demo BCN + date of birth are in `backend\seed_tokens_*.txt`). API docs: `/docs`.
Run the tests: `run_tests.bat` (backend) · `cd firmware_kit && make test` (C code) · portal smoke test: `cd web && npm install && npm run test:smoke` (needs a running server). No Node.js is needed to *use* the portal: the built app is in `web/dist` and served by the backend.

## Public link (nobody has to run anything)
[![Deploy to Render](https://render.com/images/deploy-to-render-button.svg)](https://render.com/deploy?repo=https://github.com/05afnanahamed/neodimetrix-cdac-renesas)

Step-by-step (no commands): `docs/PUBLIC_LINK.md`. The hosted site has a landing page and an **Open the live demo** button (read-only, no password, synthetic data).

## Architecture
```mermaid
flowchart LR
  A[ARIES v3 board] -->|/api/v1, HTTPS, per-record ack| SA[ARIES instance: FastAPI + PostgreSQL]
  R[RA6E2 board] -->|/api/v1, HTTPS, per-record ack| SR[RA6E2 instance: FastAPI + PostgreSQL]
  SA --> PA[Portal: staff, parent, read-only demo]
  SR --> PR[Portal: staff, parent, read-only demo]
```
One page for judges and mentors: `docs/JUDGES_OVERVIEW.md`.

## What is in the box
| Folder | Contents |
|---|---|
| `backend/` | FastAPI + SQLAlchemy 2 + Alembic. Device API, WHO engine (4 indicators), trend engine, plausibility, alerts, device QA, staff + parent API, CSV/PDF export, SSE, audit, backups. 23 tests. |
| `web/` | React + TypeScript + Vite + Tailwind + Radix (shadcn-style) + Recharts. Staff portal and parent portal (EN/TA/HI). Built output in `web/dist`. |
| `firmware_kit/` | C99 for the boards: integer WHO z-score + LUT + 7,978 test vectors, protocol helpers, real captured HTTP bytes. |
| `tools/` | `device_simulator.py` (aries_v3 / ra6e2), `gen_who_lut.py`, `gen_postman.py`, `capture_examples.py`, `gen_docs.py`, `demo_check.py`. |
| `docs/` | `DEVICE_INTEGRATION.md`, `ARIES_V3.md`, `RA6E2.md`, `openapi.json`, `postman_collection.json`, `CURL_EXAMPLES.md`, `DEPLOYMENT.md`, `DPDP_CHECKLIST.md`, `DEMO_SCRIPT.md`, `HARDWARE_TEAM_BRIEF.md`, `WHO_FILES_NEEDED.md`. |
| `deploy/`, `Dockerfile`, `docker-compose.yml` | Production-style Postgres + Caddy HTTPS setup (draft, untested here). |

## Device API at a glance (`/api/v1/device/*`, details in `docs/DEVICE_INTEGRATION.md`)
`POST /records` batch of up to 20 with a per-record ack (0 ok, 1 duplicate, 2 rejected + reason) · `POST /history` (BCN in the body) · `GET /roster` · `POST /heartbeat` · `GET /api/v1/time`.
Integers only (grams, millimetres, z x 100), flat JSON, `Content-Length`, no chunking/gzip/redirects, responses ~200 bytes. **Clear the SD queue only on ack 0 or 1.**

## Verified vs not verified
Verified here: backend tests on SQLite and PostgreSQL 16; simulator on both profiles; the C code on a PC; portal rendering in jsdom against a live server; WCAG contrast of every colour pair (>= 5.45:1).
**Not verified:** anything on real boards (TLS, AT commands, buffers), the DA16600 command set (left for the vendor manual on purpose), Docker/Render/Neon steps, real browsers/devices (no browser available: layout at 375/768/1024/1440 px, keyboard flow and the 44 px targets follow the design rules but were not visually tested), Windows (everything ran on Linux), Tamil/Hindi wording (machine-drafted, needs a native reviewer).
WHO data: all eight tables are the official WHO Child Growth Standards data (from WHO's own `anthro` package; see `backend/data/who/PROVENANCE.md`), and the server's z-scores are tested for equality with an independent port of WHO's algorithm on thousands of random children (`backend/tests/test_who_parity.py`). Still worth doing: compare a few rows with who.int, because the files came from the GitHub copy of the package.
