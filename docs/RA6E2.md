# RA6E2 team: what to build against the server

Board facts from your documents: Renesas RA6E2 QuickConnect kit, Cortex-M33 200 MHz with TrustZone, **40 KB SRAM, 128 KB flash, 4 KB data flash**, DA16600 Wi-Fi Pmod on **SCI0 (UART)**, VL53L0X and the temp/humidity Pmod on SCI1 (simple I2C), SD on SPI0, OLED on SPI1, HX711 on 2 GPIO, battery on ADC, software-standby based power design.

## Your instance
- Server: the **RA6E2 instance** (`NDM_PROJECT_PROFILE=ra6e2`). Device platform in the portal: `ra6e2`. Your token only works there; keep it (and the optional HMAC secret) in the **TrustZone secure region**.
- Read `DEVICE_INTEGRATION.md` first, then `firmware_kit/`.

## The on-device z-score (your proposal, ready to use)
- `firmware_kit/nd_zscore.c` + `wfl_lut.h` implement exactly your design: the cut-off weights at -3...+3 SD for 45-110 cm in 0.5 cm steps, both sexes, uint16 = **3668 bytes of flash**, interpolation between neighbouring rows and SD curves, WHO tail adjustment. About 0.5 KB of code, a few dozen integer operations, hardware divide.
- Validation: `wfl_test_vectors.csv` (7978 vectors). Measured against the float reference: **max |dz| = 0.02**, 100 % within your 0.05 target (on-grid and off-grid lengths, inside and beyond +/-3 SD). `make test` reproduces this on a PC; run the same vectors on the RA6E2 itself and compare.
- Send the value as `"z": <z x 100>`; the server recomputes with the full WHO tables and flags `DEVICE_MISMATCH` if the difference exceeds 0.10 (Device QA page). Expect "0 mismatches" when the LUT is correct.
- The LUT covers weight-for-length only (45-110 cm). WHO uses weight-for-height (65-120 cm) from age 731 days, and a standing height (`mode=1`) gets +0.7 cm before 731 days. For children aged 731 days or more send `z=-32768` and let the server decide (otherwise Device QA will show mismatches that are not firmware errors).

## Memory (40 KB SRAM)
| Buffer | Suggested size |
|---|---|
| request body | 2 KB (8-10 records per batch) |
| HTTP request/response | 1 KB + 1 KB |
| everything static, no malloc | target < 16 KB total |
Batches of 8-10 records keep RAM low; the server accepts up to 20.

## Power budget hooks
- IDLE: software standby, Wi-Fi Pmod off. SYNC: power the DA16600 only to flush a batch, then off. Use `POST /device/heartbeat` (battery mV, queue depth) once per sync, not once per child.
- A typical sync is two short requests: `GET /time` is optional; one `POST /device/records` of 5-10 records is about 1-2 KB up and 200 bytes down.

## DA16600 specifics to verify
See section 11.2 of the guide (command names intentionally left to the vendor manual): TLS (cert validation, SNI), maximum payload per send, receive buffering, power-down/wake time.

## Acceptance tests
1. `./test_zscore` on the board (or a unit-test build) reproduces `over_0.05=0`.
2. Portal Device QA page shows `mismatch = 0` after uploading 50 records, with mean |dz| of about 0.01.
3. Measured current per state (IDLE, SENSE, COMPUTE, SYNC) and mAh per screening, reported against your ESP32-S3 baseline.
4. Offline queue: 30 records offline, flush on reconnect, queue cleared only after acks.
