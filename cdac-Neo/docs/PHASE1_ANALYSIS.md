# Neo Dimetrix (NDM) on ARIES v3.0 — Phase 1 Analysis & Consolidated Reference

**Date:** 19 Dec 2026
**Repositories Analyzed:**
1. ESP32 Reference: `https://github.com/SaiPrasath007/Neo_Dimetrix` (local copy at `D:\Neo Dimetrix\Neo_Dimetrix`)
2. Authoritative Cloud & Backend: `https://github.com/05afnanahamed/neodimetrix-cdac-renesas` (cloned to `D:\carrer\neodimetrix-cdac-renesas`)

---

## 1. Consolidated ARIES v3.0 Hardware Pin Map (Verified Bench Configuration)

Target MCU: VEGA THEJAS32 (RV32IM, 100 MHz, **no FPU**), 256 KB SRAM (8 KB heap, 8 KB stack), 3.3 V I/O, 12 mA/pin.

| Component | Bus / Interface | ARIES v3.0 Pins & Notes |
| :--- | :--- | :--- |
| **HX711 + 10 kg Load Cell** | GPIO Bit-Bang | `DT` = GPIO16 (`J10_11`), `SCK` = GPIO17 (`J10_9`), VCC = 3.3 V |
| **VL53L0X ToF Sensor** | `I2C1` (`Wire`, requires `Wire.cpp` edit `TwoWire(1)`) | `SCL` = `J1_1`, `SDA` = `J1_2`, `XSHUT` = GPIO9 |
| **microSD Module (FAT32)** | `SPI1` (`J7`) | `CS` = GPIO10, VCC = board 3.3 V. Must declare `SPIClass SPI(1);` after includes |
| **DS3231 RTC (`0x68`)** | `I2C0` (`TwoWire I2C0bus(0)`) | `SDA` = `J10_10`, `SCL` = `J10_12` (CR2032 charging diode removed) |
| **HW-171 Keypad / PCF8574 (`0x20`)** | `I2C0` (`TwoWire I2C0bus(0)`) | Shared `SDA`/`SCL` (`J10_10`/`J10_12`), address jumpers LOW |
| **OLED 128x64 (`0x3C`)** | `I2C0` (`TwoWire I2C0bus(0)`) | `SCK` = `J10_12`, `SDA` = `J10_10`, `VDD` = 3.3 V. Max 8 pixel bytes + 1 ctrl byte per transfer (16-byte Wire buffer limit). Relies on DS3231 pull-ups (or add 4.7 kOhm) |
| **ESP-01S Wi-Fi** | `UART2` (`J5`) | ESP TX -> `J5_1` (ARIES RX), ESP RX -> `J5_2` (ARIES TX), `EN` = GPIO8 (`J2_6`, 10 kOhm to GND), GPIO0/2 pulled up 10 kOhm, 3.3 V via AMS1117 from 5 V + 470 uF + 100 nF |
| **USB Console** | `UART0` | COM8 @ 115200 baud |

### ARIES Core 1.1.3 Hard Constraints
- **No `malloc`, no `String`, no `sscanf`, no `printf`**: newlib `realloc` collides with core `malloc.c`. Use static buffers, hand-rolled parsing, and `Serial.print`.
- **I2C quirks**: Bus-wide scan reports 112/112 phantom devices. Probe single addresses with 1-byte write (`endTransmission() == 0` present, `2` absent). Never call `requestFrom()` after a NACK (blocks forever).
- **UART2**: Read UART status/data registers directly (bypass `Serial2` software buffer).

---

## 2. Cloud API Summary (`D:\carrer\neodimetrix-cdac-renesas`)

Base URL: `/api/v1` (HTTPS TLS 1.2 + SNI in production; `Authorization: Bearer <token>` on all `/device/*` calls; `Content-Length` + `Connection: close`, no chunking/gzip/redirects).
- `GET /api/v1/time`: plain-text unix seconds (no auth).
- `POST /api/v1/device/records?fmt=csv`: batch <= 20 records (max 16 KB; ARIES 3 KB buffer -> ~10 records/batch). Returns `k,c` per line (`k`: `0` stored, `1` dup, `2` reject). Clear SD queue **only** on `k == 0 || k == 1`.
- `POST /api/v1/device/history?fmt=csv`: body `{"bcn":"...","n":10}`. Returns `sex,count` then `t,weight_g,length_mm,z_x100,flags`.
- `GET /api/v1/device/roster?fmt=csv&lim=100&off=0`: camp preload (`bcn,sex,dob_yyyymmdd,last_weight_g,last_length_mm,last_z_x100,last_status`).
- `POST /api/v1/device/heartbeat`: battery, queue depth, firmware version.

---

## 3. Critical Gaps & Conflicts Identified (Phase 1)

1. **Patient Name & DOB Sync Gap**: The Master Prompt requires collecting `Name`, `Gender`, `DOB` for new patients and syncing with the cloud. However, `POST /api/v1/device/records` only accepts `bcn` and `sex` (no `name` or `dob` fields exist in `_REC_DOC` in `backend/app/api/device.py`).
2. **WHO Indicators (WAZ, HAZ, WHZ, BAZ)**:
   - Firmware (`ndm_wlz.h` & `firmware_kit/nd_zscore.c`) currently implements **WFL (weight-for-length)** only.
   - Backend `backend/data/who/` has `wfa_*.csv`, `lhfa_*.csv`, `wfh_*.csv`, `wfl_*.xlsx`, but **no BAZ (BMI-for-age) table**.
3. **ESP32 Reference Porting**: `D:\Neo Dimetrix\Neo_Dimetrix\modules\` uses ESP32-only `Preferences.h` (NVS), `String`, `Serial.printf`, `Adafruit_SSD1306`, and `Wire.begin(8,9)`. All must be replaced by SD-backed config/calibration, static C buffers, custom 8-byte-chunk OLED driver, and `TwoWire(0)`/`TwoWire(1)`.
4. **Load Cell Calibration**: Master Prompt specifies `0 g -> 500 g -> 1 kg` calibration. Current cardboard mount tests are invalid above 500 g (18 Dec series showed sign reversal and flattening above 1 kg); requires rigid wood mount + piecewise calibration table.
5. **Trend Threshold Mismatch**: Device `Watch` uses `0.5 SD` drop; backend `app/config.py` uses `trend_z_drop = 1.0`, `trend_weight_loss_pct = 2.0`, `trend_stagnation_min_gain_g = 50` over `14` days.
6. **Render Cold Start & TLS**: Free Render tier takes 30–60 s to wake (ESP bridge timeout is currently 10 s); ESP8266 HTTPS currently skips cert validation.
