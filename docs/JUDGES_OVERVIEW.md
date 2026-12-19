# Neo Dimetrix: one-page overview (for judges and mentors)

**Problem.** Child under-nutrition is often found late because weighing, measuring and plotting on WHO charts is manual, slow and error-prone in clinics and rural camps, where internet is unreliable.

**Solution.** A bedside station captures weight and length in seconds, keys the record to the child's birth-certificate number, and stores it offline on an SD card. When Wi-Fi is available it uploads in bursts. A server scores growth against the official WHO standards, flags severe (SAM) and moderate (MAM) acute malnutrition, warns when a child is *trending* toward danger, and shows it to health workers, clinicians and parents.

**Two submissions, one software platform.** The same software is deployed as two independent instances: one for the **C-DAC ARIES v3** project and one for the **Renesas RA6E2** project. Each has its own database, secret key, device tokens and demo data. Each hardware team builds only its board; the API is identical.

**Try it (no account, no password):** open the link and click **Open the live demo** (read-only, synthetic children only). Parent view: add `/parent` and click "Fill in the demo child".

## What is different about it
| | |
|---|---|
| Offline-first by design | Records queue on SD; each record is acknowledged individually, so the device clears its queue only after the server confirms. Retries never create duplicates. |
| Built for tiny devices | Flat integer JSON, batches of up to 20, responses of about 200 bytes, no JSON library needed; works with AT-command Wi-Fi modules and devices without a clock. |
| Clinically careful | Official WHO tables; the server's z-scores equal an independent port of WHO's own algorithm on thousands of random children; trend thresholds are configurable and marked "needs clinical validation"; every screen says "screening aid, not a diagnosis". |
| Trustworthy hardware loop | The server compares the board's own z-score with its WHO calculation (Device QA). The RA6E2 integer z-score uses a 3.6 KB table and stays within 0.02 z of the reference (target 0.05). |
| Privacy by default | Birth-certificate numbers are encrypted, masked in the UI, logs and exports; parents need date of birth plus a one-time code; the audit log never stores raw identifiers; the public demo is read-only. |
| Accessible | Automated accessibility audit (axe-core) passes on every page; every colour pair meets WCAG AA contrast (lowest 5.45:1); status is never shown by colour alone; three languages (English, Tamil, Hindi). |

## How it fits together
```mermaid
flowchart LR
  subgraph Field
    A[ARIES v3 board<br/>ESP8266 Wi-Fi, SD queue<br/>trend check on device]
    R[RA6E2 board<br/>DA16600 Wi-Fi, SD queue<br/>integer WHO z-score on chip]
  end
  A -->|same /api/v1 contract<br/>HTTPS, per-record ack| SA[ARIES instance<br/>FastAPI + PostgreSQL]
  R -->|same /api/v1 contract<br/>HTTPS, per-record ack| SR[RA6E2 instance<br/>FastAPI + PostgreSQL]
  SA --> W1[Portal: staff, parent, live demo]
  SR --> W2[Portal: staff, parent, live demo]
  SA -.->|WHO z-score, alerts, trend, Device QA| W1
```

## Evidence (all re-runnable)
- Backend: 43 automated tests on SQLite and PostgreSQL 16 (device API, idempotency, WHO parity, privacy, role-based access, demo-mode safety).
- Portal: 9 automated tests (every page renders against a live server; accessibility audit; read-only demo cannot edit).
- Firmware kit (C): integer z-score against 7,978 test vectors; protocol parser tested on real captured server bytes.
- Device simulator: 14 checks per platform (online, offline flush with a lost response, duplicates, bad token, malformed data).

## Honest limits
Not yet tested on the physical boards (TLS, AT-command behaviour, buffers are the hardware teams' checks, listed in `DEVICE_INTEGRATION.md`); the SMS code for parents is a demo stub; trend thresholds need clinical review; Tamil and Hindi wording needs a native reviewer; data-protection items are listed in `DPDP_CHECKLIST.md` (not legal advice).

Source, documentation, firmware kit and simulator: https://github.com/05afnanahamed/neodimetrix-cdac-renesas
