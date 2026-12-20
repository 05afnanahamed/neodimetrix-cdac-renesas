#include "input_manager.h"
#include "../include/config.h"
#include <string.h>

#ifdef ARDUINO
#include "i2c_bus.h"
#endif

static const char KEYMAP[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

static const char* MULTITAP_MAP[10] = {
    "0 ",     // 0
    "1-/",    // 1
    "ABC2",   // 2
    "DEF3",   // 3
    "GHI4",   // 4
    "JKL5",   // 5
    "MNO6",   // 6
    "PQRS7",  // 7
    "TUV8",   // 8
    "WXYZ9"   // 9
};

bool InputManager::pcfWrite(uint8_t val) {
#ifdef ARDUINO
    return ndmI2cWriteBytes(I2C0bus, I2C_ADDR_KEYPAD, &val, 1);
#else
    (void)val;
    return false;
#endif
}

bool InputManager::pcfRead(uint8_t& val) {
#ifdef ARDUINO
    if (!_available) return false;
    // pcfWrite() just succeeded with a 1-byte write right before this call,
    // so the PCF8574 is confirmed present (never use 0-byte endTransmission on ARIES).
    if (I2C0bus.requestFrom((uint8_t)I2C_ADDR_KEYPAD, (uint8_t)1) != 1) return false;
    val = (uint8_t)I2C0bus.read();
    return true;
#else
    (void)val;
    return false;
#endif
}

bool InputManager::begin() {
#ifdef ARDUINO
    _available = ndmI2cProbe(I2C0bus, I2C_ADDR_KEYPAD);
    if (_available) pcfWrite(0xFF);
    return _available;
#else
    _available = false;
    return false;
#endif
}

char InputManager::scanMatrix() {
    if (!_available) return 0;
    for (uint8_t r = 0; r < 4; r++) {
        uint8_t out = (uint8_t)(0xFF & ~(1U << r)); // Drive row r LOW, cols HIGH (input)
        if (!pcfWrite(out)) return 0;
        uint8_t inVal = 0xFF;
        if (!pcfRead(inVal)) return 0;
        for (uint8_t c = 0; c < 4; c++) {
            if ((inVal & (1U << (4 + c))) == 0) {
                pcfWrite(0xFF);
                return KEYMAP[r][c];
            }
        }
    }
    pcfWrite(0xFF);
    return 0;
}

char InputManager::pollRawKey(uint32_t nowMs) {
    char raw = scanMatrix();
    if (raw != _lastKey) {
        _lastKey = raw;
        _lastChangeMs = nowMs;
        return 0;
    }
    if ((uint32_t)(nowMs - _lastChangeMs) >= 35UL) {
        if (raw != _stableKey) {
            _stableKey = raw;
            if (raw != 0) return raw; // Rising edge (key pressed)
        }
    }
    return 0;
}

void InputManager::handleTextKey(char rawKey, char* buf, uint8_t maxLen, bool& alphaMode, uint32_t nowMs) {
    if (!buf || maxLen < 2) return;
    size_t len = strlen(buf);

    if (rawKey == '*') { // Backspace
        if (len > 0) buf[len - 1] = '\0';
        _tapKey = 0;
        return;
    }
    if (rawKey == 'C') { // Clear
        buf[0] = '\0';
        _tapKey = 0;
        return;
    }
    if (rawKey == 'A') { alphaMode = true;  _tapKey = 0; return; }
    if (rawKey == 'B') { alphaMode = false; _tapKey = 0; return; }
    if (rawKey == 'D') {
        if (len + 1 < maxLen) {
            buf[len] = (len > 0 && buf[len - 1] == '/') ? '-' : '/';
            buf[len + 1] = '\0';
        }
        _tapKey = 0;
        return;
    }

    if (rawKey >= '0' && rawKey <= '9') {
        if (!alphaMode) {
            if (len + 1 < maxLen) {
                buf[len] = rawKey;
                buf[len + 1] = '\0';
            }
            _tapKey = 0;
            return;
        }
        const char* choices = MULTITAP_MAP[rawKey - '0'];
        size_t nChoices = strlen(choices);
        if (_tapKey == rawKey && (uint32_t)(nowMs - _tapMs) < 900UL && len > 0) {
            _tapIdx = (_tapIdx + 1) % nChoices;
            buf[len - 1] = choices[_tapIdx];
        } else if (len + 1 < maxLen) {
            _tapKey = rawKey;
            _tapIdx = 0;
            buf[len] = choices[0];
            buf[len + 1] = '\0';
        }
        _tapMs = nowMs;
    }
}
