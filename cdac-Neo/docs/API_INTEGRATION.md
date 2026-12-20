# Cloud API Integration

Aligned with `05afnanahamed/neodimetrix-cdac-renesas` (`/api/v1`):
- `GET /api/v1/time`: Plain-text Unix UTC seconds (updates DS3231).
- `POST /api/v1/device/history?fmt=csv`: Fetches up to 10 prior visits (`sex,count` + CSV rows).
- `POST /api/v1/device/records?fmt=csv`: Uploads up to 10 queued records per batch (fits 3 KB ARIES buffer). Queue cursor advances ONLY on ack `0` (stored) or `1` (duplicate); permanent rejects (`k=2, c!=6`) move to `dead_letter.csv`.
- **Render Cold Start:** `NDM_HTTP_TIMEOUT_MS` is set to `45000 ms` to tolerate 30–60 s free-tier wakeups.
