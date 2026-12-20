# NEO DIMETRIX (NDM) — ARIES v3.0 Firmware

Offline-first bedside pediatric growth assessment station built on the **C-DAC ARIES v3.0 rev 1.1** (VEGA THEJAS32, RV32IM, 100 MHz, no FPU, 256 KB SRAM, 3.3 V I/O).

## Features
- **Offline-First Workflow:** Full screening, WHO Z-score calculation (WHZ/WFL, WAZ, HAZ), historical Z-score chart on 128x64 OLED, early growth deviation detection, and append-only CRC32 SD database.
- **Patient Identification:** Birth Certificate ID (BCN) lookup via Cloud, Local SD Card, or Camp Preload (`Load to SD`), plus New Patient Registration (`/` allowed for unnamed infants).
- **1-Minute Non-Blocking Acquisition:** EWMA filtering (`ALPHA = 0.20` weight, `0.25` height) with outlier rejection and progress bar.
- **Cloud Synchronization:** ESP-01S UART2 bridge talking to the authoritative `neodimetrix-cdac-renesas` FastAPI backend (`/api/v1/time`, `/device/history`, `/device/records`).

## Quick Setup
1. **Arduino IDE 2.3.8 (VEGA ARIES Core 1.1.3):**
   - Apply the `Wire.cpp` edit (`TwoWire Wire = TwoWire(1);`) so `Wire` maps to `I2C1` (VL53L0X) while `I2C0bus = TwoWire(0)` serves OLED, DS3231, and PCF8574.
   - Install `Adafruit_VL53L0X` library.
   - Copy `include/config.h.example` to `include/config.h` (or place `config.txt` on the SD card).
2. **Prepare microSD Card (FAT32):**
   - Copy `data/WHO_REFERENCE/*.csv` to `/NEO_DIMETRIX/WHO_REFERENCE/` on the SD card.
   - Copy `config.txt.example` to `/NEO_DIMETRIX/config.txt` and fill in your Wi-Fi SSID, password, server host, and device Bearer token.
3. **Upload to ARIES v3.0:**
   - Short jumper `J12`, select `COM8`, use *Sketch -> Upload Using Programmer* (VEGA FLASHER).

## Documentation
- [Hardware Pin Mapping](docs/PIN_MAPPING.md)
- [Software Architecture](docs/ARCHITECTURE.md)
- [Cloud API Integration](docs/API_INTEGRATION.md)
- [Backend Changes Needed](docs/BACKEND_CHANGES_NEEDED.md)
- [Testing & Validation](docs/TESTING.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
