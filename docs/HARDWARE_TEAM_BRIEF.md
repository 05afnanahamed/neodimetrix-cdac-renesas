# Message for the hardware teams (copy, paste, send)

**Neo Dimetrix: the software side is ready for you.** Two independent servers (one per submission) run the same API: C-DAC ARIES v3 team uses the ARIES instance, Renesas RA6E2 team uses the RA6E2 instance. Everything is in the repo/zip:

- `docs/DEVICE_INTEGRATION.md`: field table, **real raw HTTP request/response bytes**, sequence diagrams, retry/backoff, the SD-queue rules, AT command patterns.
- `docs/ARIES_V3.md` / `docs/RA6E2.md`: what each board has to build, memory budgets, acceptance tests.
- `firmware_kit/`: plain C, no malloc/JSON/FPU: batch builder, HTTP framing, ack and history parsers, queue-clear rule, backoff; **RA6E2: the integer WHO z-score** (3,668 bytes flash) with 7,978 test vectors (measured max error 0.02 z vs your 0.05 target). `make test` runs on a PC.
- `tools/device_simulator.py`: behaves like a board (online, offline flush with lost response, duplicates, bad token, malformed data). Postman collection and curl examples in `docs/`.

**The one rule:** remove a record from the SD queue only when the server's per-record answer is `k=0` (ok) or `k=1` (duplicate). Anything else (timeout, error, no answer) means keep it and retry.

**What we need from you (reply to the thread):**
1. Does HTTPS work from your Wi-Fi module? (TLS 1.2, SNI, certificate validation, certificate chain size.) If not, we start with plain HTTP on a laptop on the same Wi-Fi.
2. Maximum bytes per send call and receive buffer size (decides the batch size; the server accepts up to 20 records).
3. Is the child's sex entered on the keypad (0/1/2) or only taken from the portal roster?
4. OK to use the proposed flag bits (bit0 SAM, bit1 MAM, bit2 TREND_DANGER, bit3 LOW_BATTERY, bit4 UNSTABLE, bit5 SEX_UNKNOWN, bit6 OUT_OF_RANGE, bit7 TEMP_COMPENSATED)?
5. Where is `seq` stored so it survives power loss and an SD swap? (If the counter is lost, use a new random `ep`.)
6. RA6E2: run `wfl_test_vectors.csv` through your integer routine on the board and tell us the max error.

Server address for bring-up: `http://<my-laptop-ip>:8000` (ARIES) and `:8001` (RA6E2), device tokens will be sent privately (never in the group chat).
