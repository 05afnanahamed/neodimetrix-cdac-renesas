# Data-protection checklist (India, DPDP Act 2023) as engineering tasks
**Not legal advice.** The Act and its Rules contain specific duties for children's data and for notice, consent, breach reporting and retention. Have a qualified person confirm applicability and details before real use. Status: DONE = implemented and tested here, PART = partly, TODO = not built.

| # | Task | Status | Where / note |
|---|---|---|---|
| 1 | Collect only what is needed (data minimisation): the device record has no name, address or phone | DONE | `docs/DEVICE_INTEGRATION.md` section 4 |
| 2 | Birth-certificate number never stored in clear for lookup, never in logs; encrypted at rest in the DB column, keyed hash for lookup, masked in UI/logs/exports for field workers | DONE | `security.py`, `staff.py`, `export.py` |
| 3 | Guardian consent captured per child (flag + timestamp); parent access blocked without consent | DONE | `children.consent`, `/parent/*` |
| 4 | Consent text/versioning, proof of who gave it, **verifiable parental consent** flow, withdrawal button | TODO | needs policy decision |
| 5 | Purpose limitation: data used for growth screening only; no advertising or profiling of children | PART | no such code exists; write it into the privacy notice |
| 6 | Notice in plain language (and Tamil/Hindi) before collection | TODO | text to be written and shown at registration |
| 7 | Access control by role, enforced on the server; parents see only their child, via DOB + OTP | DONE | `need(...)`, tests `test_exports_and_rbac`, `test_parent_flow...` |
| 8 | Audit log of logins, views, edits, exports (no raw BCN, hashed IPs) | DONE | `audit_log`, Audit page |
| 9 | Passwords hashed with argon2; device tokens stored hashed; rotation and revocation | DONE | `security.py`, Devices page |
| 10 | TLS in transit | PART | production proxy (Caddy) config provided, not tested here; device TLS to be verified by hardware team |
| 11 | Encryption at rest for database and backups (disk/volume or provider encryption) | TODO | enable at the hosting layer; encrypt backup files |
| 12 | Secrets management: `NDM_SECRET_KEY` rotation plan and key backup (losing it makes BCNs unreadable) | TODO | |
| 13 | Rate limiting and lockout on login/OTP | PART | per-IP limits exist; per-account lockout TODO |
| 14 | Real OTP delivery (SMS provider, template, cost, India DLT rules) | TODO | OTP is a stub (`NDM_OTP_DEV_ECHO` off in production) |
| 15 | Data principal rights: access (parent view/CSV), correction (profile edit) | PART | erasure/portability request workflow TODO |
| 16 | Deletion/anonymisation of a child on request, with cascade to measurements, alerts, notes | TODO | add an admin endpoint + audit entry |
| 17 | Retention period and an automatic purge job | TODO | decide the period; implement a scheduled job |
| 18 | Breach response: detection, 72-hour style internal runbook, notification template, contact list | TODO | |
| 19 | Grievance contact shown in the portal and parent view | TODO | |
| 20 | Processor/hosting agreements, data location (India region preferred), sub-processors listed | TODO | decide hosting first |
| 21 | Backups with tested restore; backup retention matches retention policy | PART | `scripts/backup.py` exists; restore drill TODO |
| 22 | Remove demo accounts/passwords and demo seed data from production | TODO | checklist item for go-live |
| 23 | Children's data: no tracking, no behavioural monitoring, no targeted advertising | DONE | none implemented |
| 24 | "Screening aid, not a diagnosis" shown in UI, exports and API docs | DONE | every page, CSV `notice` column, PDF |
| 25 | Security testing: dependency scan, basic penetration test, input validation review | TODO | validation exists on every endpoint; run `pip-audit` / `npm audit` |
