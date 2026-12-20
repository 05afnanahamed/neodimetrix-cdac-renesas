# Testing & Validation

## 1. PC Logic & Unit Tests (Verified with MinGW g++/gcc)
Run from `NEO_DIMETRIX_ARIES_V3/`:
```bat
gcc -std=c99 -c src/nd_proto.c -o test/nd_proto.o
g++ -std=c++14 -Iinclude -Isrc test/test_all.cpp src/rtc_manager.cpp src/ewma_filter.cpp src/who_zscore.cpp src/growth_trend.cpp src/patient_manager.cpp src/sd_card.cpp src/load_cell.cpp test/nd_proto.o -o test/test_all.exe -lm
test\test_all.exe
```

## 2. Physical Hardware Validation (Required on ARIES v3.0 Bench)
- Compile and upload `NEO_DIMETRIX_ARIES_V3.ino` in Arduino IDE 2.3.8 (Core 1.1.3).
- Verify OLED I2C0 rendering with DS3231 connected (pull-ups).
- Perform `0g -> 500g -> 1kg` calibration on the **rigid wood mount** (not cardboard).
- Verify `450..1100 mm` VL53L0X accuracy and ESP-01S `45s` Render cold-start sync.
