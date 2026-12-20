// NEO DIMETRIX - ESP-01S UART2 Diagnostic (tests both custom bridge & AT firmware)
#define PIN_ESP_EN 8

void sendAndPrint(const char* label, const char* cmd) {
    while (Serial2.available()) Serial2.read();
    Serial.print("Sending ["); Serial.print(label); Serial.print("]: ");
    Serial.println(cmd);
    Serial2.print(cmd);
    unsigned long t0 = millis();
    char buf[128];
    uint8_t n = 0;
    while (millis() - t0 < 1500) {
        while (Serial2.available() && n + 1 < sizeof(buf)) {
            buf[n++] = (char)Serial2.read();
        }
    }
    buf[n] = '\0';
    Serial.print("Reply ("); Serial.print(n); Serial.println(" bytes):");
    Serial.println(n ? buf : "(NONE)");
    Serial.println("---");
}

void setup() {
    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0 < 2000)) {}

    Serial.println("\n=== ESP-01S UART2 DIAG ===");
    pinMode(PIN_ESP_EN, OUTPUT);
    digitalWrite(PIN_ESP_EN, LOW);
    delay(200);
    digitalWrite(PIN_ESP_EN, HIGH);
    Serial2.begin(115200);
    delay(1500); // Wait for ESP-01S boot

    // Drain boot message if any
    while (Serial2.available()) {
        Serial.write(Serial2.read());
    }
    Serial.println();

    sendAndPrint("BRIDGE HELLO @115200", "~1 HELLO FFFF\n");
    sendAndPrint("AT @115200", "AT\r\n");
    sendAndPrint("AT+CWJAP? @115200", "AT+CWJAP?\r\n");

    Serial.println("\n--- Switching UART2 to 9600 baud ---");
    Serial2.begin(9600);
    delay(100);
    while (Serial2.available()) Serial2.read();
    sendAndPrint("AT @9600", "AT\r\n");
    sendAndPrint("AT+CWJAP? @9600", "AT+CWJAP?\r\n");

    // Restore 115200 for pass-through
    Serial2.begin(115200);
}

void loop() {
    // Pass-through: type in Serial Monitor to talk directly to ESP-01S
    while (Serial.available()) Serial2.write(Serial.read());
    while (Serial2.available()) Serial.write(Serial2.read());
}
