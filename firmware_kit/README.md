# Neo Dimetrix firmware kit (for the ARIES v3 and RA6E2 teams)

Plain C99. No malloc, no JSON library, no floating point, no libm. Host-tested; drop the `.c/.h` files into your project.

| File | What it gives you | Size |
|---|---|---|
| `nd_zscore.c/.h` + `wfl_lut.h` | WHO weight-for-length z-score x100 in integers (RA6E2 needs it; ARIES can use it too) | 3668 B LUT + ~0.5 KB code |
| `wfl_test_vectors.csv` | 7978 vectors `sex,length_mm,weight_g,expected_z_x100` from the float reference | n/a |
| `nd_proto.c/.h` | build the batch JSON and the HTTP request, parse HTTP status/length, ack (JSON or CSV), history CSV, queue-clear rule, backoff | ~3 KB code |
| `nd_at_esp8266.c/.h` | REFERENCE ESP8266 AT transport: init, Wi-Fi join, TCP/SSL, chunked `CIPSEND`, `+IPD` reassembly, error codes. Tested against a fake modem and the real server (`make test_at`), **not** on a real module | ~2 KB code |
| `examples/` | REAL raw HTTP request/response bytes captured from the server | n/a |

## Run the tests on a PC (MinGW, WSL or any gcc)
```
make test
```
Expected: `vectors=7978 max|dz|=0.02 over_0.05=0 PASS` and `PASS (0 failures)`.

## The five rules
1. **Clear a record from the SD queue only when its ack is 0 (ok) or 1 (duplicate)** (`nd_may_clear`). No response, a timeout or an HTTP error means: keep everything and retry.
2. Every record has a `seq` that is **persisted before** the record is queued and never reused.
3. HTTP/1.1, `Content-Length`, `Connection: close`. The server never sends chunked data, gzip or redirects.
4. Integers only: `w` grams, `l` millimetres, `z` = z x 100, `-32768` = "not computed".
5. A rejected record (ack 2) will be rejected again: move it to a dead-letter file and carry on, do not retry it forever.

ESP8266 driver test (needs a running server and a device token, Linux/macOS/WSL):
```
make test_at HOST=127.0.0.1 PORT=8000 TOKEN=ndm_xxx DEV=ARIES01
```

To regenerate the LUT and vectors after the WHO tables change: `python tools/gen_who_lut.py`.
