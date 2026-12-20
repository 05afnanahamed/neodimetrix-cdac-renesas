# Backend Changes Needed (`neodimetrix-cdac-renesas`)

To support 100% of the Master Coding Prompt workflow on the server side:
1. **Patient Name & DOB Sync from Device:** Currently `POST /api/v1/device/records` (`backend/app/api/device.py`) only accepts `bcn` and `sex`. Add optional `name` (allowing `"/"`) and `dob` (`YYYY-MM-DD`) fields—or a `POST /api/v1/device/patient` endpoint—so new patients registered offline on ARIES sync their Name and DOB to the portal.
2. **Patient Profile Lookup in `POST /device/history`:** Currently `POST /device/history?fmt=csv` returns `sex,count` only. Returning `name` and `dob_yyyymmdd` (similar to `GET /device/roster`) allows Option A (`Fetch from Cloud`) to populate full patient details without requiring a separate roster pull.
3. **WHO BAZ (BMI-for-Age) Dataset:** Add `bfa_boys.csv` and `bfa_girls.csv` to `backend/data/who/` and `backend/app/clinical/who.py` if BAZ Z-score is required alongside WAZ, HAZ, and WHZ/WLZ.
4. **Trend Threshold Alignment:** Decide whether the dashboard should also surface the device's `-0.5 SD` early-watch flag (`Watch`) or keep `-1.0 SD` (`NDM_TREND_Z_DROP`) as the server danger threshold.
