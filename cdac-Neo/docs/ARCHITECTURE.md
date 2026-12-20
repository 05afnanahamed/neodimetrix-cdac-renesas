# Software Architecture

Modular C/C++ architecture designed for ARIES Core 1.1.3 (no `malloc`, no `String`, no `sscanf`/`printf` in firmware, static buffers only, stack < 6 KB):

- `NEO_DIMETRIX_ARIES_V3.ino`: Entry point (`setup`/`loop`).
- `src/assessment_manager.*`: Non-blocking finite state machine (Stages 1–10).
- `src/i2c_bus.*`: ARIES-safe `TwoWire(0)`/`TwoWire(1)` probe & 16-byte-safe transfers.
- `src/display.*`: Custom SSD1306 driver (8-byte chunks) + 5x7 font + Z-score chart.
- `src/input_manager.*`: PCF8574 4x4 matrix scanner with debounce + multi-tap text entry.
- `src/rtc_manager.*`: DS3231 UTC clock + leap-year-aware calendar age math.
- `src/ewma_filter.*`: Reusable 1-minute non-blocking EWMA & spike rejection filter.
- `src/load_cell.*`: HX711 driver + 3-step `0g -> 500g -> 1kg` piecewise calibration.
- `src/height_sensor.*`: VL53L0X driver (`450..1100 mm`).
- `src/sd_card.*`: `SPI1` FAT32 database (`PATIENTS/`, `PENDING_UPLOAD/`, `WHO_REFERENCE/`, `SYSTEM_LOGS/`), CRC32 queue, persistent `seq`/`ep`.
- `src/who_zscore.*`: Offline WHO LMS + tail extension (SRAM WFL LUT + SD WFA/LHFA CSVs).
- `src/growth_trend.*`: Early growth deviation detection + server-aligned danger rules.
- `src/patient_manager.*`: BCN & DOB validation.
- `src/wifi_manager.*` & `src/cloud_sync.*`: ESP-01S UART2 bridge + `nd_proto` HTTP/1.1 sync.
