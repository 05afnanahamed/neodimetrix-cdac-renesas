# Put the portal on a public link (nobody needs to run anything)

*Screening aid, not a diagnosis.* After this, anyone can open your link and click **Open the live demo**: no account, no password, read-only, synthetic data only. Your own admin login (with a password) still works for changes.

You do this once, in the browser. No commands on your PC are needed (the only commands are the three `git` lines to upload the code, which you already did before).

## What you get
- Two permanent links, one per submission: `https://neodimetrix-aries.onrender.com` (ARIES) and `https://neodimetrix-ra6e2.onrender.com` (RA6E2). Render may add letters if a name is taken; the real link is shown on each service page.
- A landing page for visitors, then the live portal (dashboard, children, WHO charts, devices, Device QA) and the parent view (`/parent`, with a "fill in the demo child" button).
- Each link has its own database, secret key, device tokens and demo data. Nothing is shared.

## Step 1: two free databases on Neon (about 10 minutes)
1. Go to **neon.tech** and sign up (GitHub or Google).
2. Create a project named `neodimetrix-aries` (pick the region closest to you). When it opens, click **Connect**, make sure **Connection pooling is OFF**, and **copy the connection string** (it starts with `postgresql://`). Paste it into a notes file and label it ARIES.
3. Create a second project named `neodimetrix-ra6e2` and copy its string the same way, label it RA6E2.
   - If the free plan will not let you create a second project: in the first project open **Databases**, create a database called `nd_ra6e2`, and for the RA6E2 string use the ARIES string with the last part (the database name, after the final `/` and before any `?`) changed to `nd_ra6e2`. The two instances still use separate databases.
Keep the strings private: they contain the database password. You do not need to edit them (the app accepts the `postgresql://` form).

## Step 2: deploy both on Render (about 10-15 minutes of clicking)
1. Go to **render.com** and sign up with your **GitHub** account (allow it to see the repository `neodimetrix-cdac-renesas`).
2. Click **New +**, then **Blueprint**, choose the repository, and continue. Render reads `render.yaml` and lists two web services: `neodimetrix-aries` and `neodimetrix-ra6e2`.
3. It asks for **NDM_DATABASE_URL** for each service: paste the ARIES string for the aries service and the RA6E2 string for the ra6e2 service. Everything else is filled in automatically (including a random secret key and a random admin password).
4. Click **Apply** and wait. The first start takes 5-10 minutes: it installs the packages, creates the tables, loads the WHO tables and creates 30 synthetic children.
5. Open each service in Render. When its status says **Live**, click the link at the top (`https://....onrender.com`). You should see the Neo Dimetrix landing page and an **Open the live demo** button.
   You can also use the one-click button in the README: https://render.com/deploy?repo=https://github.com/05afnanahamed/neodimetrix-cdac-renesas

## Step 3: get what you need from the logs and settings
- **Device tokens for the hardware teams:** Render > the service > **Logs**, near the first start you will see lines like `ARIES01 (aries_v3) token=ndm_...`. Copy them privately (logs are visible only to you). Better: sign in as admin (below) and create fresh tokens on the **Devices** page.
- **Admin password:** Render > the service > **Environment** > `NDM_DEMO_PASSWORD` > show. Sign in at `/login` as `admin@demo.local`. You can also choose your own: edit that value and redeploy.
- **Test a device against the public link** (from your PC, optional): `python tools\device_simulator.py all --profile aries_v3 --dev ARIES01 --token <TOKEN> --url https://neodimetrix-aries.onrender.com`. Expect `14/14 checks passed`.

## What to send people
Just the link. For the mentor/judges: "Open the link, click **Open the live demo**." For parents: add `/parent` and click **Fill in the demo child**.

## Honest limits (read once)
- **Free services sleep when idle.** The first visit after a quiet period takes 30-60 seconds to wake up. Open your link a minute before a demo. Two always-awake free services may use more than the free monthly hours; check Render's current free-tier terms.
- **Free databases have size and time limits** (check Neon's current terms). If a database is ever lost, the services re-create tables and demo data on the next start.
- **Demo mode must stay off for real data.** `NDM_PUBLIC_DEMO=true` is set only for this demo. For real children's data set it to `false`, set `NDM_OTP_DEV_ECHO` to `false`, add an SMS provider, and read `DPDP_CHECKLIST.md`.
- **Boards over the public link need HTTPS to work on the module.** Until the hardware team confirms HTTPS (see `DEVICE_INTEGRATION.md` section 12), they bring up over your local Wi-Fi with `run_aries.bat lan` / `run_ra6e2.bat lan`.
- I tested the same start command and settings locally (production mode on PostgreSQL, the HTTPS rule, demo mode, the landing page). I could **not** test Render's and Neon's sign-up and dashboards: if a screen differs from these steps, tell me what it shows.

## Fallback if Render is not possible for you: a temporary public link from your PC
Needs your PC and the two server windows to stay on; the link changes each time.
```
winget install --id Cloudflare.cloudflared
```
Close and reopen the Anaconda Prompt, run `run_all.bat`, then in two new prompts:
```
cloudflared tunnel --url http://127.0.0.1:8000
cloudflared tunnel --url http://127.0.0.1:8001
```
Each prints an `https://....trycloudflare.com` link; the landing page and demo button work the same.
