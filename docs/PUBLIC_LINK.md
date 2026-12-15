# Put it on a public link (anyone can open it by clicking)

*Screening aid, not a diagnosis.* Only synthetic demo data is inside. Pick one:

| | A. Quick tunnel (today) | B. Render + Neon (permanent, free tier) |
|---|---|---|
| Time | about 5 minutes | about 30-40 minutes |
| Link | random `https://xxxx.trycloudflare.com`, changes every time | fixed `https://neodimetrix-aries.onrender.com` (name may differ) |
| Needs your PC on | yes | no |
| Cold start | none | free services sleep after idle: first open takes 30-60 s |
| Good for | showing the mentor now | the contest submission, judges |

**Before you share ANY link:** the repository is public and shows the demo password `ChangeMe!123`. Change it.
Local instances: open a prompt in `backend`, `set NDM_ENV_FILE=.env.aries`, then
`python -m scripts.set_password --demo-all "Your-Long-Passphrase-1"` (repeat with `.env.ra6e2`). Hosted instances: you choose it as `NDM_DEMO_PASSWORD` (below).

## A. Quick tunnel (Cloudflare, no account)  [not tested by me]
1. Install once: `winget install --id Cloudflare.cloudflared`, then close and reopen the Anaconda Prompt.
2. Start the servers as usual (`run_all.bat`).
3. In a new prompt: `cloudflared tunnel --url http://127.0.0.1:8000`. After a few seconds it prints an address like `https://random-words.trycloudflare.com`. That is your public ARIES link. For RA6E2 open another prompt: `cloudflared tunnel --url http://127.0.0.1:8001`.
4. Keep those windows open; closing one ends its link. If the live indicator shows "Polling" instead of "Live", that is normal: the portal refreshes every 15 seconds.

## B. Render + Neon (permanent)  [draft: not tested by me; free-tier limits change, check their pricing pages]
1. **Neon (database):** sign up at neon.tech, create a project (choose a region near you, e.g. Singapore). Create two databases in it: `nd_aries` and `nd_ra6e2`. For each database copy its connection string (direct, not "pooled") and change the start from `postgresql://` to `postgresql+psycopg://` (keep the rest, including `?sslmode=require`).
2. **Render (hosting):** sign up at render.com with GitHub. New > **Blueprint** > pick the repository `neodimetrix-cdac-renesas` > Apply. It reads `render.yaml` and creates two web services (ARIES and RA6E2).
3. Render asks for the values marked "sync: false" **per service**: `NDM_DATABASE_URL` (the matching Neon string for that service) and `NDM_DEMO_PASSWORD` (choose a long passphrase). Everything else is filled in (a random `NDM_SECRET_KEY` is generated for each service).
4. Wait for the first deploy (5-10 minutes). The first start runs the migrations, loads the WHO tables and seeds 30 synthetic children.
5. Open the service page > **Logs**: near the top of the first start you will see the device tokens and the parent demo login (`BCN=...  DOB=...`). Copy them privately (logs are visible only to you).
6. Open `https://<your-service>.onrender.com`, sign in `admin@demo.local` with your `NDM_DEMO_PASSWORD`, check `/health`.
7. Test a device from your PC against the public URL:
   `python tools\device_simulator.py all --profile aries_v3 --dev ARIES01 --token <TOKEN> --url https://<your-service>.onrender.com`
   (RA6E2: `--profile ra6e2 --dev RA6E201`). Expect `14/14 checks passed`.
8. The services start in production mode: plain HTTP is refused and a placeholder secret key stops the server from starting (that guard is intentional).

Caveats: free services sleep when idle (wake them before a demo by opening the link a minute earlier); two always-awake services may exceed the free monthly hours; the free database has storage limits; a seeded demo database is reset only if you delete the database.

## What to give people
- The two links, the staff login `admin@demo.local` + your password (and `doctor@demo.local`, `field@demo.local` for the other roles), and the parent demo login (`/parent`, BCN and DOB from the logs; the demo OTP appears on screen).
- Do not put device tokens in public places. Create real device tokens on the Devices page.

## Boards over a public link
The hosted services use HTTPS (TLS 1.2/1.3) and require SNI. The ESP8266 AT stack and the DA16600 may not manage that (see `DEVICE_INTEGRATION.md` section 12). Until the hardware team has confirmed HTTPS, bring-up stays on the local network over plain HTTP (`run_aries.bat lan`).
