# Troubleshooting

- **OLED not responding on bare I2C0:** Keep DS3231 connected (provides pull-ups) or add 4.7 kOhm pull-ups on SDA/SCL to 3.3 V.
- **"data size exceeded" on I2C:** Never send > 16 bytes in one `Wire` transfer. `display.cpp` uses 8 pixel bytes + 1 control byte.
- **Link error with `SD.h`:** Ensure `SPIClass SPI(1);` is defined in `sd_card.cpp` after `#include <SD.h>`.
- **ESP-01S "ERR net":** Check 2.4 GHz Wi-Fi, firewall on LAN port, and ensure Render server has woken up (first request may take 30–60 s).
- **Load cell non-linear > 500 g:** Check A+/A- wiring and ensure flex-zone clearance on a rigid wood mount.
