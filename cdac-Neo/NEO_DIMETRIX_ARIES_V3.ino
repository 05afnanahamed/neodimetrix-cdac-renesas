// NEO DIMETRIX (NDM) - ARIES v3.0 rev 1.1 Main Sketch
// Offline-first pediatric growth assessment & cloud synchronization station.

#include "include/config.h"
#include "src/assessment_manager.h"

static AssessmentManager g_app;

void setup() {
    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0 < 1500UL)) {}
    Serial.println("NEO DIMETRIX ARIES v3.0 Booting...");
    g_app.begin();
}

void loop() {
    g_app.update(millis());
}
