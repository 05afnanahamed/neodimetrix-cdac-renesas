# 3-minute hackathon demo script (works for either submission)

**Before you start (2 minutes of prep):** `run_all.bat`, open the instance you present (`http://127.0.0.1:8000` ARIES or `:8001` RA6E2) in a browser, sign in `admin@demo.local` / `ChangeMe!123`. Keep a second Anaconda Prompt ready in the `tools` folder. Open `backend\seed_tokens_<platform>.txt` for the device token and the parent demo login line.

| Time | Say | Do |
|---|---|---|
| 0:00 | "Child under-nutrition is caught late because weighing, measuring and plotting on WHO charts is manual. Neo Dimetrix captures weight and length in seconds, even offline, and syncs to one portal." | Dashboard: point at screenings today, open SAM/MAM alerts, devices online. |
| 0:30 | "Everything here is synthetic demo data. The alerts inbox ranks who needs action first." | Click Acknowledge on one alert (toast + instant update). Open a SAM child. |
| 0:50 | "The server recomputes the official WHO z-score, shows three growth charts with -3 to +3 SD bands, and warns when a child is trending toward danger, before crossing the line." | On the profile show weight-for-length chart, switch to weight-for-age, show the trend warning box, click PDF report. |
| 1:25 | "The board works offline. Watch: 45 queued records are flushed in bursts, one response is lost on purpose, nothing is lost or duplicated." | In the second prompt: `python device_simulator.py offline-flush --profile aries_v3 --dev ARIES01 --token <TOKEN>` (RA6E2: `--profile ra6e2 --dev RA6E201 ... --url http://127.0.0.1:8001`). Back on the dashboard: numbers and the recent feed update by themselves (Live indicator). |
| 2:00 | **ARIES:** "ARIES pulls each child's last visits as a tiny CSV and runs the trend on the device." **RA6E2:** "RA6E2 computes the z-score on the chip from a 3.6 KB table; the server checks it: Device QA." | ARIES: Devices page (battery, queue, firmware). RA6E2: Device QA page: mean difference about 0.01 z, 2 flagged records on purpose. |
| 2:20 | "Parents get a simple view in their language." | New tab `/parent`: BCN and DOB from the token file line, click Send code, use the demo code, switch to Tamil. Show "On track / Needs attention" with icon + text and one chart. |
| 2:45 | "Two projects, one codebase, two fully separate deployments. Screening aid, not a diagnosis; thresholds await clinical validation." | Show the other instance in another tab (different data, own tokens). |

**If something breaks:** (1) server window closed: `run_aries.bat`. (2) simulator says 401: wrong token/platform pairing: use the token from the matching `seed_tokens_*.txt`. (3) page empty: the database was deleted: `setup_all.bat`.
