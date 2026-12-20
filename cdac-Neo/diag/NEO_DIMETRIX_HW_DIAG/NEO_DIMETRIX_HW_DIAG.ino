// NEO DIMETRIX - ARIES v3.0 Standalone Hardware & OLED Diagnostic Sketch
// Prints complete status of I2C0 (OLED, RTC, Keypad), I2C1 (VL53L0X),
// SPI1 (SD), HX711, and UART2 (ESP-01S), plus live keypad & sensor loop.

#include <Wire.h>
#include <SPI.h>
#include <SD.h>

SPIClass SPI(1);
TwoWire I2C0bus = TwoWire(0);

#define PIN_HX711_DT   16
#define PIN_HX711_SCK  17
#define PIN_VL53_XSHUT 9
#define PIN_SD_CS      10
#define PIN_ESP_EN     8

bool probe1Byte(TwoWire& bus, uint8_t addr) {
    bus.beginTransmission(addr);
    bus.write((uint8_t)0x00);
    return (bus.endTransmission() == 0);
}

bool oledCmd(uint8_t addr, uint8_t c) {
    I2C0bus.beginTransmission(addr);
    I2C0bus.write((uint8_t)0x00);
    I2C0bus.write(c);
    return (I2C0bus.endTransmission() == 0);
}

void testOled(uint8_t addr) {
    Serial.print("OLED init @ 0x"); Serial.print(addr, HEX); Serial.print(" ... ");
    static const uint8_t seq[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xFF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF
    };
    for (uint8_t i = 0; i < sizeof(seq); i++) {
        if (!oledCmd(addr, seq[i])) {
            Serial.print("FAILED at cmd idx "); Serial.println(i);
            return;
        }
    }
    Serial.println("OK!");

    Serial.println("OLED: Forcing ALL PIXELS ON (0xA5) for 1.5s...");
    oledCmd(addr, 0xA5);
    delay(1500);
    oledCmd(addr, 0xA4);

    Serial.println("OLED: Drawing striped pattern (8-byte chunks)...");
    oledCmd(addr, 0x21); oledCmd(addr, 0); oledCmd(addr, 127);
    oledCmd(addr, 0x22); oledCmd(addr, 0); oledCmd(addr, 7);
    for (uint16_t chunk = 0; chunk < 128; chunk++) {
        I2C0bus.beginTransmission(addr);
        I2C0bus.write((uint8_t)0x40);
        for (uint8_t b = 0; b < 8; b++) {
            I2C0bus.write((uint8_t)((b & 1) ? 0xAA : 0x55));
        }
        I2C0bus.endTransmission();
    }
    Serial.println("OLED: Pattern sent!");
}

void setup() {
    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0 < 2000)) {}

    Serial.println("\n==========================================");
    Serial.println("  NEO DIMETRIX ARIES v3.0 HARDWARE DIAG");
    Serial.println("==========================================");

    I2C0bus.begin();
    I2C0bus.setClock(100000);
    Wire.begin();
    Wire.setClock(100000);

    // 1. I2C0 Probe
    Serial.println("\n[1] I2C0 Bus (SDA=J10_10, SCL=J10_12):");
    uint8_t addrs[] = {0x3C, 0x3D, 0x68, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
    bool has3C = false, has3D = false, has68 = false, has20 = false;
    for (uint8_t i = 0; i < sizeof(addrs); i++) {
        bool ok = probe1Byte(I2C0bus, addrs[i]);
        Serial.print("  0x"); Serial.print(addrs[i], HEX);
        Serial.println(ok ? " -> ACK (FOUND)" : " -> NACK");
        if (addrs[i] == 0x3C && ok) has3C = true;
        if (addrs[i] == 0x3D && ok) has3D = true;
        if (addrs[i] == 0x68 && ok) has68 = true;
        if (addrs[i] == 0x20 && ok) has20 = true;
    }

    // 2. OLED Test
    Serial.println("\n[2] OLED Display Test:");
    if (has3C) testOled(0x3C);
    else if (has3D) testOled(0x3D);
    else Serial.println("  SKIP: Neither 0x3C nor 0x3D answered! Check wiring & 4.7k pull-ups (DS3231).");

    // 3. RTC Test
    Serial.println("\n[3] DS3231 RTC (0x68):");
    if (has68) {
        I2C0bus.beginTransmission(0x68);
        I2C0bus.write((uint8_t)0x00);
        if (I2C0bus.endTransmission() == 0 && I2C0bus.requestFrom((uint8_t)0x68, (uint8_t)7) == 7) {
            uint8_t r[7];
            for (int i = 0; i < 7; i++) r[i] = I2C0bus.read();
            auto b2d = [](uint8_t b){ return ((b >> 4) * 10) + (b & 0x0F); };
            Serial.print("  UTC: 20"); Serial.print(b2d(r[6])); Serial.print("-");
            Serial.print(b2d(r[5] & 0x1F)); Serial.print("-"); Serial.print(b2d(r[4] & 0x3F));
            Serial.print(" "); Serial.print(b2d(r[2] & 0x3F)); Serial.print(":");
            Serial.print(b2d(r[1] & 0x7F)); Serial.print(":"); Serial.println(b2d(r[0] & 0x7F));
        } else {
            Serial.println("  Read failed");
        }
    } else {
        Serial.println("  NOT FOUND");
    }

    // 4. VL53L0X on I2C1
    Serial.println("\n[4] I2C1 VL53L0X (SCL=J1_1, SDA=J1_2, XSHUT=GPIO9):");
    pinMode(PIN_VL53_XSHUT, OUTPUT);
    digitalWrite(PIN_VL53_XSHUT, LOW); delay(10);
    digitalWrite(PIN_VL53_XSHUT, HIGH); delay(10);
    Serial.println(probe1Byte(Wire, 0x29) ? "  0x29 -> ACK (FOUND)" : "  0x29 -> NACK (NOT FOUND)");

    // 5. SD Card on SPI1
    Serial.println("\n[5] microSD (SPI1, CS=GPIO10):");
    if (SD.begin(PIN_SD_CS)) {
        Serial.println("  SD Mount OK");
        Serial.print("  /NEO_DIMETRIX/WHO_REFERENCE/wfa_boys.csv: ");
        Serial.println(SD.exists("/NEO_DIMETRIX/WHO_REFERENCE/wfa_boys.csv") ? "EXISTS" : "MISSING");
        Serial.print("  /NEO_DIMETRIX/config.txt: ");
        Serial.println(SD.exists("/NEO_DIMETRIX/config.txt") ? "EXISTS" : "MISSING");
    } else {
        Serial.println("  SD Mount FAILED");
    }

    // 6. HX711
    Serial.println("\n[6] HX711 (DT=GPIO16, SCK=GPIO17):");
    pinMode(PIN_HX711_SCK, OUTPUT);
    pinMode(PIN_HX711_DT, INPUT);
    digitalWrite(PIN_HX711_SCK, LOW);
    delay(200);
    Serial.print("  DT pin state: ");
    Serial.println(digitalRead(PIN_HX711_DT) == LOW ? "LOW (READY)" : "HIGH (NOT READY/UNPLUGGED)");

    // 7. ESP-01S UART2
    Serial.println("\n[7] ESP-01S (UART2, EN=GPIO8):");
    pinMode(PIN_ESP_EN, OUTPUT);
    digitalWrite(PIN_ESP_EN, HIGH);
    Serial2.begin(115200);
    delay(200);
    Serial2.print("~1 HELLO FFFF\n");
    unsigned long wt = millis();
    char rep[64]; uint8_t rlen = 0;
    while (millis() - wt < 600) {
        while (Serial2.available() && rlen + 1 < sizeof(rep)) {
            rep[rlen++] = (char)Serial2.read();
        }
    }
    rep[rlen] = '\0';
    Serial.print("  ESP reply: ");
    Serial.println(rlen ? rep : "(no response)");

    Serial.println("\n[8] Live Keypad (0x20) + Heartbeat running...");
    if (!has20) Serial.println("  NOTE: 0x20 did not ACK!");
}

void loop() {
    static unsigned long lastHb = 0;
    if (millis() - lastHb >= 3000) {
        lastHb = millis();
        Serial.print("[DIAG] Alive ms="); Serial.println(millis());
    }

    // Live keypad scan at 0x20
    static const char KM[4][4] = {
        {'1','2','3','A'}, {'4','5','6','B'}, {'7','8','9','C'}, {'*','0','#','D'}
    };
    for (uint8_t r = 0; r < 4; r++) {
        uint8_t out = (uint8_t)(0xFF & ~(1U << r));
        I2C0bus.beginTransmission(0x20);
        I2C0bus.write(out);
        if (I2C0bus.endTransmission() != 0) break;
        if (I2C0bus.requestFrom((uint8_t)0x20, (uint8_t)1) == 1) {
            uint8_t v = I2C0bus.read();
            for (uint8_t c = 0; c < 4; c++) {
                if ((v & (1U << (4 + c))) == 0) {
                    Serial.print("[KEYPAD] Pressed: "); Serial.println(KM[r][c]);
                    delay(250);
                }
            }
        }
    }
    delay(20);
}

