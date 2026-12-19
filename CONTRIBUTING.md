# How we work on this repo (C-DAC ARIES and Renesas RA6E2)

One repository, one `main` branch, two Render services (`neodimetrix-aries`, `neodimetrix-ra6e2`) that both deploy from `main`.
The server code is shared; each board has its own profile and device tokens.

## Rules
1. **Nobody pushes to `main` directly.** Work on a branch, open a pull request, the owner merges it.
   Branch names: `aries/<topic>`, `ra6e2/<topic>`, `backend/<topic>`, `web/<topic>`, `docs/<topic>`.
2. **Every pull request must pass CI** (backend tests + firmware tests). Run `run_tests.bat` before you push.
3. **Start each session with** `git checkout main && git pull`, then branch. Small PRs, merged the same day, avoid conflicts.
4. **Platform code lives in its own folder:** `firmware_kit/` is the shared C protocol layer. Put board-specific firmware in
   `firmware/aries/` and `firmware/ra6e2/`. Do not edit the other board's folder without asking its owner.
5. **Backend changes that touch the device API** (`backend/app/api/device.py`, `services/ingest.py`) need a test in `backend/tests/`
   and a note in `docs/DEVICE_INTEGRATION.tmpl.md` (then run `python tools/gen_docs.py`). Both boards depend on that API.
6. **Never commit secrets:** `.env`, `seed_tokens_*.txt`, device tokens, Render environment values, Wi-Fi passwords.
   A token pasted into a commit or chat must be rotated.
7. **Database changes need an Alembic migration** (`cd backend && alembic revision -m "..."`), never a manual table edit.

## Who owns what
| Area | Owner |
|---|---|
| Repository, Render services, merges to `main` | Afnan (05afnanahamed) |
| RA6E2 firmware and DA16600 Wi-Fi bring-up | Tamilselvan (tamilselvanj13-ag) |
| ARIES firmware | (fill in) |
| Backend / WHO / portal | (fill in) |

## Day-to-day flow
```
git checkout main && git pull
git checkout -b ra6e2/da16600-upload
... work, commit ...
run_tests.bat
git push -u origin ra6e2/da16600-upload     # then open a Pull Request on GitHub
```
After the owner merges, Render redeploys automatically (a few minutes). Check the service's Logs tab if the page stays blank.

## DA16600 demo note (RA6E2)
The DA16600 `AT+NWHTC` command in stock firmware may not be able to send an `Authorization` header. The RA6E2 Render service therefore sets
`NDM_ALLOW_QUERY_TOKEN=true`, so `POST /api/v1/device/records?token=<device token>` works for the demo. Safeguards: it is off by default,
it only works for uploading records (a leaked token cannot read the roster or history), and the server's access log masks the token.
Render's own edge logs may still show the URL, so use it for the demo only, switch it to `false` when the header route works, and rotate the device token afterwards.
