#include "i2c_bus.h"

#ifdef ARDUINO
TwoWire I2C0bus = TwoWire(0);

void ndmI2cInit() {
    I2C0bus.begin();
    I2C0bus.setClock(100000);
    Wire.begin();
    Wire.setClock(100000);
}

bool ndmI2cProbe(TwoWire& bus, uint8_t addr) {
    // ARIES Core 1.1.3 quirk: zero-byte probe ACKs all addresses.
    // A 1-byte write returns 0 (ACK) or 2 (NACK) reliably per single address.
    bus.beginTransmission(addr);
    bus.write((uint8_t)0x00);
    uint8_t err = bus.endTransmission();
    return (err == 0);
}

bool ndmI2cWriteBytes(TwoWire& bus, uint8_t addr, const uint8_t* data, uint8_t len) {
    // Respect 16-byte Wire buffer limit
    if (len > 16) return false;
    bus.beginTransmission(addr);
    for (uint8_t i = 0; i < len; i++) {
        bus.write(data[i]);
    }
    return (bus.endTransmission() == 0);
}

bool ndmI2cReadReg(TwoWire& bus, uint8_t addr, uint8_t reg, uint8_t* out, uint8_t len) {
    if (len == 0 || len > 16) return false;
    bus.beginTransmission(addr);
    bus.write(reg);
    // Never call requestFrom() after NACK on ARIES Core 1.1.3 (blocks forever)
    if (bus.endTransmission() != 0) return false;
    uint8_t got = bus.requestFrom(addr, len);
    if (got != len) return false;
    for (uint8_t i = 0; i < len; i++) {
        out[i] = (uint8_t)bus.read();
    }
    return true;
}
#endif
