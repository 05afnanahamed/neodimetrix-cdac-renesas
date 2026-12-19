# ARIES v3 team: what to build against the server

Board facts from your documents: THEJAS32 (VEGA ET1031, RV32IM, 100 MHz, **no FPU**), 256 KB SRAM, 3.3 V I/O, no on-board Wi-Fi.
Your design (bench pinout): ESP-01S (ESP8266, AT firmware) on **UART2**, UART0 = USB console at 115200, FAT32 microSD on SPI, HX711, **OLED and the PCF8574 keypad on I2C0**, **VL53L0X on I2C1**, buzzer/RGB LED on PWM, battery on 1 ADC. (The keypad is read through the PCF8574 I2C expander, not through 8 GPIO pins; the earlier version of this document had the ESP8266 on UART1, VL53L0X on I2C0 and OLED on I2C1.)

## Your instance
- Server: the **ARIES instance** (`NDM_PROJECT_PROFILE=aries_v3`). Device platform in the portal: `aries_v3`. Your token only works there.
- Read `DEVICE_INTEGRATION.md` first, then `firmware_kit/`.

## What the ARIES firmware does differently (the "trend on the device" design)
1. Before measuring a child: `POST /device/history?fmt=csv` with `{"bcn":"...","n":4}` (about 150 bytes back). Parse with `nd_parse_history_csv` (no JSON, no heap).
2. Measure weight (g) and length (mm); integers only. Compute the local warning from history with integer maths: weight loss since the last visit, z drop >= 1.00 (use the server's `z_x100` values in the history), simple slope over 3-5 points. Thresholds must match the server config (server defaults in `app/config.py`, all labelled "needs clinical validation").
   The first line of the response is now `sex,count,dob_yyyymmdd,name`: use `nd_parse_history_profile` to fill the patient's name and DOB on the device in the same call ("Fetch from cloud"). Offline-registered children do the opposite: send `name` and `dob` in the first record (see `DEVICE_INTEGRATION.md`, section 4).
   **Early watch vs danger:** the device's own early-watch (about -0.5 SD) is a local, informational flag. The server computes the same idea itself from the history (`WATCH`, `NDM_TREND_WATCH_Z_DROP`, default 0.5 SD, flag bit 11) and the portal shows it as a "Watch" badge, separate from the TREND alert (`NDM_TREND_Z_DROP`, default 1.0 SD). The device does not need to send it: flag bits 0-7 are all in use. Keep the device threshold equal to the server's setting.
3. You do **not** need the WHO table on the device: send `z=-32768`. The server computes the official z-score and flags. (If you want an instant SAM/MAM flag offline you may reuse `firmware_kit/nd_zscore.c`: it is 3.6 KB and needs no FPU.)
4. Append the record to the SD queue and upload when online (rules in section 6 of the guide).

## Memory (256 KB SRAM is generous)
| Buffer | Suggested size |
|---|---|
| request body (20 records) | 4 KB |
| response buffer | 1 KB (typical response is about 210 bytes) |
| history rows | 10 x 12 bytes |

## Reference transport code
`firmware_kit/nd_at_esp8266.c` is a ready-to-adapt ESP8266 AT driver (you provide a UART write and a UART read-with-timeout function). It was tested against a fake modem and the real server, not a real ESP8266: treat it as a head start and verify against the Espressif AT manual for your flashed firmware version.

## ESP8266 specifics to verify
2.4 GHz only. `AT+CIPSEND` carries a limited number of bytes per call (VERIFY, often 2048): send long requests in several calls. TLS on the ESP8266 AT stack is limited (see checklist in section 12). Start with plain HTTP to a laptop on the same LAN (`NDM_ALLOW_PLAIN_HTTP=true`, run uvicorn with `--host 0.0.0.0` and open the Windows firewall for the port).

## Acceptance tests (copy into your test plan)
1. Known weights (e.g. 2.000 kg, 5.000 kg) read within tolerance; known distances give the right millimetres.
2. Pull the Wi-Fi in the middle of an upload: no record lost, none duplicated in the portal.
3. 45 offline records flush in 3 bursts; the queue file is empty afterwards; the portal shows 45 records.
4. Reboot between measuring and sending: records keep unique `seq`; clock-less records show "(est.)" times.
5. History pull for a child with 4 visits returns 4 rows; for a new child returns `count 0` and the visit still uploads.
