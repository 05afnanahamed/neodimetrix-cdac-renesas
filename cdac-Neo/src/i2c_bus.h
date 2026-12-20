#ifndef NDM_I2C_BUS_H
#define NDM_I2C_BUS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef ARDUINO
#include <Wire.h>
// I2C0: OLED (0x3C), PCF8574 Keypad (0x20), DS3231 RTC (0x68)
// I2C1: VL53L0X (0x29) via core Wire (requires Wire.cpp TwoWire(1) edit)
extern TwoWire I2C0bus;

void ndmI2cInit();
// ARIES Core 1.1.3 safe probe: 1-byte write, returns true only if endTransmission() == 0
bool ndmI2cProbe(TwoWire& bus, uint8_t addr);
bool ndmI2cWriteBytes(TwoWire& bus, uint8_t addr, const uint8_t* data, uint8_t len);
bool ndmI2cReadReg(TwoWire& bus, uint8_t addr, uint8_t reg, uint8_t* out, uint8_t len);
#endif

#endif // NDM_I2C_BUS_H
