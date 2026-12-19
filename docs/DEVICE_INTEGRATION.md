# Neo Dimetrix: device integration guide (ARIES v3 and RA6E2)

Audience: the firmware teams. The software side is finished and tested; this is everything needed to talk to it.
*Screening aid, not a diagnosis.* Items marked **VERIFY** were not tested on real hardware: check them on your module.

1. [Big picture](#1-big-picture) · 2. [Transport and TLS](#2-transport-and-tls) · 3. [Authentication](#3-authentication) · 4. [Records and fields](#4-records-and-fields)
5. [Endpoints with real bytes](#5-endpoints-with-real-bytes) · 6. [The SD queue rules](#6-the-sd-queue-rules) · 7. [Time](#7-time-no-rtc) · 8. [Sequence diagrams](#8-sequence-diagrams)
9. [Retry and backoff](#9-retry-and-backoff) · 10. [Sex, roster and new children](#10-sex-roster-and-new-children) · 11. [AT command sequences](#11-at-command-sequences)
12. [Checklist: what the hardware team must verify](#12-what-the-hardware-team-must-verify) · 13. [Test with the simulator](#13-test-before-the-board-exists) · 14. [Troubleshooting](#14-troubleshooting)

## 1. Big picture
- **One API, two deployments.** The ARIES and RA6E2 projects each have their own server URL, database, tokens and demo data; the API is identical.
- **Device side:** measure, store the record on SD, compute a local warning (RA6E2: z-score from the LUT; ARIES: trend from history), and upload in bursts when Wi-Fi is available.
- **Server side:** authoritative WHO z-scores (weight-for-length/height, weight-for-age, length/height-for-age), alerts, trend engine, portals. The server also **compares your z with its own** (Device QA page).
- Base path `/api/v1`. All numbers are integers.

## 2. Transport and TLS
- HTTP/1.1, `Content-Length` on every request, `Connection: close`. The server sends `Content-Length` responses, **never** chunked encoding, gzip or redirects (`3xx`). A 2-record batch response is about 210 bytes including headers; a full 20-record batch response measured 623 bytes (under 1 KB).
- Request size limit 16 KB, batch limit **20 records** (a record is about 190 bytes, so 20 records ~ 3.8 KB). Use fewer if your RAM is tight: batches of 5-10 work fine.
- **Production uses HTTPS (TLS 1.2).** Plain HTTP exists only for bring-up (`NDM_ALLOW_PLAIN_HTTP=true`) and must be off in production; with it off the server answers `403 {"ok":0,"e":"https"}`.
- **VERIFY on each module (ESP8266 AT firmware, DA16600):** supported TLS versions and cipher suites; whether it validates the server certificate (and which root/intermediate it needs); maximum certificate-chain size; SNI support (the free hosting tiers need SNI); maximum bytes per send call; receive buffer size; connect/read timeouts. Report the results so we can choose between a direct TLS connection and a small TLS-terminating proxy.

## 3. Authentication
- `Authorization: Bearer <token>` on every device call except `GET /time`. The token is shown once when an admin registers the device in the portal (Devices page) and is stored hashed. Tokens can be rotated or revoked at any time; a revoked device gets `401 {"ok":0,"e":"auth"}`.
- Optional signature: `X-Sig: <hex HMAC-SHA256 of the exact request body>` using the device's HMAC secret (tick "HMAC" when registering). If a device is registered with HMAC required, unsigned requests get `401 {"ok":0,"e":"sig"}`. Store token and secret in the secure area (RA6E2: TrustZone secure region).
- A device only works on the server instance of its own platform (`aries_v3` token on the ARIES server, `ra6e2` token on the RA6E2 server). `simulator` devices work on both.
- Rate limit: 60 requests/minute per device (`429` with `Retry-After`).

## 4. Records and fields
Batch body (flat JSON, short keys, integers only):
`{"dev":"<device code>","mn":<ms since boot at send time>,"r":[ {record}, ... ]}`

| Key | Meaning | Type / range | Required |
|---|---|---|---|
| `seq` | per-device sequence number, **persisted**, never reused | uint32 | yes |
| `ep` | epoch: bump it if the counter was lost (SD swapped/wiped); use a random uint16 | uint16, default 0 | no |
| `bcn` | birth-certificate number | string 6-20 chars `A-Z 0-9 - /` (lower case is upper-cased) | yes |
| `sex` | 0 unknown, 1 male, 2 female | 0..2, default 0 | no |
| `w` | weight in **grams** | uint16; accepted 300..30000 | yes |
| `l` | length/height in **millimetres** | uint16; accepted 300..1300 | yes |
| `mode` | 0 recumbent (lying), 1 standing | 0..1, default 0 | no |
| `tmp` | temperature, C x 10 | int16 | no |
| `bat` | battery in mV | uint16 | no |
| `z` | on-device weight-for-length z x 100; **-32768 = not computed** | int16 | no |
| `fl` | flags bitfield (below) | uint16 | no |
| `t` | unix seconds, **0 if the clock is unknown** | uint32 | no |
| `tq` | time quality: 0 none, 1 set by hand, 2 synced from the server | 0..3 | no |
| `m` | monotonic milliseconds since boot when the measurement was taken | uint32 | recommended if `t`=0 |
| `fw` | firmware version | string <= 12 chars | no |
| `name` | child's name, so a child registered offline on the device appears with a name in the portal | string 1-60 chars of `A-Z a-z 0-9 space . ' / -` (no comma, no quote); extra spaces are collapsed | no |
| `dob` | date of birth, so age-based z-scores (weight-for-age, length-for-age, BMI-for-age) work from the first visit | string `YYYY-MM-DD`, between today and 6 years back | no |

`name` and `dob` are **optional profile fields**: send them with the first visit of an offline-registered child (sending them every time is harmless). The server fills them in only when the portal does not have them yet; a value entered by staff in the portal is never overwritten. When DOB or sex becomes known this way, the server re-derives the child's earlier visits. A malformed `name`/`dob` rejects **that record** with code 1 (schema), a future or older-than-6-years `dob` with code 2 (range); the rest of the batch is unaffected. `name` and `dob` are not part of the duplicate check, so a retried record stays a duplicate (`k`=1).

The server builds the record id `uid = <dev>-<seq>` (or `<dev>-<ep>-<seq>`); do not send it. **Strict types:** `"w":"6000"` (a string) or `6000.5` (a float) is rejected with code 1.

**Flags `fl`** (proposed, agree on them): bit0 SAM, bit1 MAM, bit2 TREND_DANGER, bit3 LOW_BATTERY, bit4 UNSTABLE_READING, bit5 SEX_UNKNOWN, bit6 OUT_OF_RANGE, bit7 TEMP_COMPENSATED.
The server returns its own flags in history (`f`/last column) using the same bits plus bit8 DEVICE_MISMATCH, bit9 TIME_ESTIMATED, bit10 PLAUSIBILITY, bit11 WATCH (early watch: the z-score fell by at least `NDM_TREND_WATCH_Z_DROP`, default 0.5 SD, since the previous visit but less than the danger threshold `NDM_TREND_Z_DROP`, default 1.0 SD; computed by the server only, informational, never raises an alert).

**Per-record acknowledgement `k`:** `0` ok (stored), `1` duplicate (already stored with identical data), `2` rejected. Reason `c` for rejects: `1` schema/type, `2` range (impossible weight/length), `4` conflict (same `seq` but different data), `5` bad birth-certificate number, `6` server error (safe to retry later).
**Whole-request errors:** `400 json|schema|bcn`, `401 auth|sig`, `403 dev|https`, `413 size|batch`, `429 rate`. Body is `{"ok":0,"e":"<code>"}`.

## 5. Endpoints with real bytes
Everything below was captured from a running server (token redacted). `\r\n` is shown literally, the real bytes are CR LF.

### 5.1 `POST /api/v1/device/records` (batch ingest)
Request:
```
POST /api/v1/device/records HTTP/1.1\r\n
Host: 127.0.0.1:8002\r\n
Connection: close\r\n
Authorization: Bearer ndm_EXAMPLE_TOKEN_REDACTED\r\n
Content-Type: application/json\r\n
Content-Length: 344\r\n
\r\n
{"dev":"RA6E201","mn":3000,"r":[{"seq":1,"bcn":"EX0000000001","sex":1,"w":5200,"l":580,"mode":0,"bat":3870,"z":-40,"fl":0,"t":1794028512,"tq":2,"m":1000,"fw":"0.9.1","name":"Example Child","dob":"2026-04-23"},{"seq":2,"bcn":"EX0000000001","sex":1,"w":5700,"l":590,"mode":0,"bat":3870,"z":-2,"fl":0,"t":1795842912,"tq":2,"m":2000,"fw":"0.9.1"}]}
```
Response:
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 58\r\n
content-type: application/json\r\n
Connection: close\r\n
\r\n
{"ok":1,"ts":1797657312,"r":[{"s":1,"k":0},{"s":2,"k":0}]}
```
Second upload where record 2 is a retry (duplicate) and record 4 has an impossible weight (rejected, code 2):
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 78\r\n
content-type: application/json\r\n
Connection: close\r\n
\r\n
{"ok":1,"ts":1797657312,"r":[{"s":3,"k":0},{"s":2,"k":1},{"s":4,"k":2,"c":2}]}
```
Line-based ack (`?fmt=csv`): one `k,c` line per request record, **in request order** (no JSON parsing needed):
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 4\r\n
content-type: text/plain; charset=utf-8\r\n
Connection: close\r\n
\r\n
0,0
```

### 5.2 `POST /api/v1/device/history` (last N visits, for on-device trend)
The birth-certificate number goes in the body, not in the URL, so it never lands in access logs. `GET /device/history/{bcn}` also works for bring-up only.
Request (CSV response):
```
POST /api/v1/device/history?fmt=csv HTTP/1.1\r\n
Host: 127.0.0.1:8002\r\n
Connection: close\r\n
Authorization: Bearer ndm_EXAMPLE_TOKEN_REDACTED\r\n
Content-Type: application/json\r\n
Content-Length: 28\r\n
\r\n
{"bcn":"EX0000000001","n":4}
```
Response: first line `sex,count,dob_yyyymmdd,name`, then `t,weight_g,length_mm,z_x100,flags` newest first (`z` and flags are the server's). Default 4 visits, maximum 10. `dob_yyyymmdd` is `0` and `name` is empty when the server does not know them (unknown child or not entered yet); the name is last because it may contain spaces, and it never contains a comma. Parsers written for the older `sex,count` header keep working: they stop reading the header line after `count`. `nd_parse_history_profile()` in the firmware kit reads `dob` and `name` (this is what "fetch the patient from the cloud" uses to fill the on-device profile in one call). In the JSON form the same values are `d` and `nm`.
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 128\r\n
content-type: text/plain; charset=utf-8\r\n
Connection: close\r\n
\r\n
1,4,20260423,Example Child
1797655512,6150,601,26,0
1797653712,6100,600,22,0
1795842912,5700,590,-2,0
1794028512,5200,580,-49,0
```
JSON form (`n=2`):
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 147\r\n
content-type: application/json\r\n
Connection: close\r\n
\r\n
{"x":1,"n":2,"d":20260423,"nm":"Example Child","h":[{"t":1797655512,"w":6150,"l":601,"z":26,"f":0},{"t":1797653712,"w":6100,"l":600,"z":22,"f":0}]}
```
An unknown birth-certificate number returns `200` with `count 0` (a first visit is normal, not an error).

### 5.3 `GET /api/v1/device/roster?fmt=csv&lim=100&off=0` (camp roster, download before going offline)
Header line `facility,total,count,offset` (facility is `0` when the device has none), then `bcn,sex,dob_yyyymmdd,last_weight_g,last_length_mm,last_z_x100,last_status,name` (status 0 none, 1 normal, 2 MAM, 3 SAM; `name` is the last column, may contain spaces, never a comma, empty if unknown; in JSON it is `n`). Page with `off`/`lim` (max 200).
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 60\r\n
content-type: text/plain; charset=utf-8\r\n
Connection: close\r\n
\r\n
0,1,1,0
EX0000000001,1,20260423,6150,601,26,1,Example Child
```

### 5.4 `POST /api/v1/device/heartbeat` and `GET /api/v1/time`
Heartbeat body `{"bat":3850,"q":<queue depth>,"fw":"0.9.1"}` returns `{"ok":1,"ts":<unix>}`. Use it so the Devices page shows battery and queue depth.
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 24\r\n
content-type: application/json\r\n
Connection: close\r\n
\r\n
{"ok":1,"ts":1797657312}
```
```
HTTP/1.1 200 OK\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 10\r\n
content-type: text/plain; charset=utf-8\r\n
Connection: close\r\n
\r\n
1797657312
```
### 5.5 Error example (bad token)
```
HTTP/1.1 401 Unauthorized\r\n
date: Sat, 19 Dec 2026 05:15:11 GMT\r\n
cache-control: no-store\r\n
content-length: 19\r\n
content-type: application/json\r\n
Connection: close\r\n
\r\n
{"ok":0,"e":"auth"}
```

## 6. The SD queue rules
1. Create the record, **increment `seq` and persist it to SD first**, then append the record to the queue file. Never reuse a `seq`.
2. Upload in batches. After the HTTP response, parse the per-record acks.
3. **Remove from the queue only the records whose ack is `0` or `1`.** Everything else stays. No response, timeout, TLS error, HTTP `5xx`/`429`: keep all records and retry with backoff.
4. Ack `2` with reason `1, 2, 4, 5` is permanent: move that record to a dead-letter file (and show a warning) instead of retrying forever. Reason `6` is temporary.
5. If the SD card is replaced/wiped and the counter is lost, set a new random `ep` (uint16) and restart `seq` at 0: ids stay unique.
6. Flush the file system after every append and before power-down; the server tolerates duplicates, so "at least once" delivery is safe.
`firmware_kit/nd_proto.c` implements these rules (`nd_may_clear`, `nd_is_permanent_reject`).

## 7. Time (no RTC)
- Send `t` (unix seconds) if you know it, with `tq` 1 (set by hand) or 2 (synced). If you do not know it send `t=0, tq=0` **and** `m` (ms since boot at measurement) plus `mn` (ms since boot at send time, once per batch).
- The server reconstructs `measured_at = received_at - (mn - m)/1000` and marks the record "time estimated". This is exact as long as the board did not reboot between measuring and sending; if it did, send the monotonic counter only for records of the current boot.
- Get the time with `GET /api/v1/time` (plain text unix seconds, no auth) when online and keep a software clock.

## 8. Sequence diagrams
Online visit:
```mermaid
sequenceDiagram
  participant D as Device
  participant S as Server
  D->>S: POST /device/history (bcn) [ARIES: trend on device]
  S-->>D: sex,count + last visits (CSV)
  Note over D: measure, compute z (RA6E2 LUT), local warning
  D->>D: persist seq, append record to SD queue
  D->>S: POST /device/records (batch)
  S-->>D: 200 {"r":[{"s":1,"k":0}]}
  D->>D: remove acked records from SD queue
```
Offline camp, then flush:
```mermaid
sequenceDiagram
  participant D as Device
  participant S as Server
  Note over D: before leaving: GET /roster, GET /time
  loop each child, offline
    D->>D: measure, persist seq, append to SD queue
  end
  Note over D: Wi-Fi returns
  D->>S: POST /device/records (up to 20)
  S-->>D: acks k=0..2
  D->>D: clear only k=0 or k=1
  D->>S: next batch until queue empty
  D->>S: POST /device/heartbeat (queue depth 0)
```
Lost response (the dangerous case):
```mermaid
sequenceDiagram
  participant D as Device
  participant S as Server
  D->>S: POST batch (seq 10..14)
  S-->>D: response lost (Wi-Fi dropped)
  Note over D: no ack: keep all 5 in the queue
  D->>S: retry the same batch after backoff
  S-->>D: k=1 duplicate for all 5
  D->>D: clear them (duplicate is an ack)
```

## 9. Retry and backoff
- Network/TLS error, timeout (suggest 10 s connect, 15 s read), HTTP `5xx`, `429`: retry with exponential backoff `1 s, 2 s, 4 s ... 60 s` plus 0-25 % random jitter; obey `Retry-After`.
- HTTP `401/403`: stop and show "device not authorised" (do not hammer the server); `400/413`: reduce the batch or fix the body.
- After 5 consecutive failures stay in offline mode and try again after the next measurement or every 5 minutes.
- Never delete data because a request failed.

## 10. Sex, roster and new children
- The WHO z-score needs the child's **sex**. Send `sex` 1/2 with every record when you know it (keypad), or rely on the roster the portal pre-registered. With `sex=0` and no registered child the server stores the record, creates a "stub child" and shows **"Needs sex / DOB"** in the portal; the z-score is filled in automatically once staff complete the profile.
- An unknown birth-certificate number never blocks a visit: it creates a stub child.
- Date of birth and name can now come from the device (`dob`, `name` in the record) or from the portal; gestational age is entered in the portal only. If both give a value, the portal's is kept.

## 11. AT command sequences
**All sequences below are generic patterns. VERIFY every command, response string and limit against the vendor AT manual before relying on them.**

### 11.1 ESP-01S (ESP8266 AT firmware) on ARIES UART2 (UART0 stays the USB console)
```
AT                                   -> OK
AT+CWMODE=1                          -> OK              (station mode)
AT+CWJAP="<ssid>","<password>"       -> WIFI CONNECTED / WIFI GOT IP / OK   (2.4 GHz only)
AT+CIPMUX=0                          -> OK              (single connection)
AT+CIPSTART="TCP","<host>",80        -> CONNECT / OK    (plain HTTP, bring-up only)
AT+CIPSTART="SSL","<host>",443       -> CONNECT / OK    (HTTPS: VERIFY cert checking, SNI, memory)
AT+CIPSEND=<n>                       -> > ; then write n bytes of the HTTP request -> SEND OK
                                        (one call carries a limited number of bytes: VERIFY the limit (often 2048);
                                         send long bodies with several CIPSEND calls on the same connection)
+IPD,<len>:<bytes>                   <- response data arrives as +IPD chunks: collect until CLOSED or Content-Length bytes
CLOSED                               <- server closes (Connection: close)
AT+CIPCLOSE                          -> OK              (if still open)
```
**Reference code:** `firmware_kit/nd_at_esp8266.c` implements exactly this flow in C (init, join, TCP/SSL connect, chunked `CIPSEND`, `+IPD` reassembly, `CLOSED`, error mapping) with no malloc. It is tested on a PC against a FAKE ESP8266 that talks to the real server (`make test_at`): 20-record batches through 4 `CIPSEND` calls with the modem delivering 1, 7 or 64 bytes per read, resend giving all duplicates, `SEND FAIL`, silent modem, refused connection, too-small buffer, bad token. It has not been run on a real ESP8266, so verify every command string and limit against the Espressif AT manual for your firmware.

Notes: `Content-Length` must be known before you start sending the body, so build the JSON in RAM first (`nd_build_batch`), or measure it with a dry-run `snprintf(NULL,0,...)`. Do not run the AT port and a debug console on the same UART.

### 11.2 DA16600 Wi-Fi Pmod on RA6E2 SCI0 (UART)
The DA16600 AT command set is vendor specific and **was not available to me, so no command names are given here on purpose**. Use this checklist with the Renesas DA16600 AT command guide and fill in the real commands:
```
1. <reset / ready check>                       expect: ready banner or OK
2. <set station mode and join the 2.4/5 GHz AP> expect: connected + IP obtained
3. <open TCP (bring-up) or TLS (production) client socket to host:port>
4. <send N bytes>  (our request: headers + body, see section 5)  VERIFY max bytes per call
5. <read response bytes>  until the socket closes or Content-Length bytes arrived
6. <close socket>
7. <TLS: configure root CA / SNI / certificate validation>   VERIFY
8. <power down / sleep the module between syncs>  (power budget: the Wi-Fi module is the largest load)
```
Because the DA16600 is the module of the RA6E2 kit and also offers an on-module TCP/IP and TLS stack, it may let you skip the TLS-proxy question that the ESP8266 raises: please test an HTTPS request to the staging server early.

## 12. What the hardware team must verify
| # | Item | ESP8266 / ARIES | DA16600 / RA6E2 |
|---|---|---|---|
| 1 | HTTPS works (TLS 1.2, SNI, cert chain size, validation on/off) | | |
| 2 | Max bytes per send call and receive buffer size | | |
| 3 | A 210-byte response and a 1 KB response are received intact | | |
| 4 | The stack does not follow redirects or needs chunked decoding (server never sends them) | | |
| 5 | Connect/read timeouts and what the module does when Wi-Fi drops mid-request | | |
| 6 | `seq` survives power loss; behaviour after an SD swap (use `ep`) | | |
| 7 | Integer z-score matches `wfl_test_vectors.csv` (RA6E2: required, |dz| <= 0.05; measured 0.02) | n/a | |
| 8 | Weight/length scale: known weights and distances give correct grams/millimetres | | |
| 9 | Request size for 20 records fits in RAM (or use smaller batches) | | |
| 10 | Clearing the queue only after ack: test by unplugging Wi-Fi mid-upload | | |

## 13. Test before the board exists
```
python tools/device_simulator.py all --profile aries_v3 --dev ARIES01 --token <TOKEN> --url http://<server>:8000
python tools/device_simulator.py all --profile ra6e2   --dev RA6E201 --token <TOKEN> --url http://<server>:8001
cd firmware_kit && make test        # C code against the same bytes
```
The simulator covers: online visits, offline then flush in bursts of 20 with a lost response, duplicates and conflicts, bad token, malformed data. It is also a reference for the retry logic.

## 14. Troubleshooting
| Symptom | Likely cause |
|---|---|
| `401 {"e":"auth"}` | wrong/rotated/revoked token, or a token from the other platform's server |
| `401 {"e":"sig"}` | HMAC over different bytes than were sent (sign the exact body) |
| `403 {"e":"https"}` | server runs in production mode: use HTTPS |
| `403 {"e":"dev"}` | `dev` in the body differs from the device code the token belongs to |
| every record `k=2,c=1` | a field has the wrong type (string/float instead of integer) |
| `k=2,c=4` | same `seq` reused with different data: the counter was not persisted |
| z missing in portal ("Needs sex / DOB") | `sex=0` and the child is not pre-registered |
| times look wrong ("est.") | `t=0`: send `m` and `mn`, or sync the clock with `/time` |
| `429` | more than 60 requests/minute: batch more, call less |
