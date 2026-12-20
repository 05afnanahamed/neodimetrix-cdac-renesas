# Hardware Pin Mapping — ARIES v3.0 rev 1.1

| Peripheral | Bus / Interface | ARIES v3.0 Pin | Address / Notes |
| :--- | :--- | :--- | :--- |
| **HX711 + 10 kg Load Cell** | GPIO Bit-Bang | `DT = GPIO16` (`J10_11`), `SCK = GPIO17` (`J10_9`) | VCC 3.3 V; 8 kg max total load |
| **VL53L0X ToF Sensor** | `I2C1` (`Wire`) | `SCL = J1_1`, `SDA = J1_2`, `XSHUT = GPIO9` | `0x29`; requires `Wire.cpp` `TwoWire(1)` |
| **microSD Module** | `SPI1` (`J7`) | `CS = GPIO10` | Board 3.3 V; `SPIClass SPI(1);` |
| **DS3231 RTC** | `I2C0` (`I2C0bus`) | `SDA = J10_10`, `SCL = J10_12` | `0x68`; CR2032 charging diode removed |
| **HW-171 Keypad (PCF8574)** | `I2C0` (`I2C0bus`) | `SDA = J10_10`, `SCL = J10_12` | `0x20`; A0-A2 LOW |
| **OLED 128x64 (SSD1306)** | `I2C0` (`I2C0bus`) | `SDA = J10_10`, `SCL = J10_12` | `0x3C`; 8-byte chunked Wire transfers |
| **ESP-01S Wi-Fi Bridge** | `UART2` (`J5`) | `RX = J5_1`, `TX = J5_2`, `EN = GPIO8` (`J2_6`) | AMS1117 3.3 V from 5 V + 470 uF + 100 nF |
| **USB Console** | `UART0` | USB (CP2102N, COM8) | 115200 baud |
