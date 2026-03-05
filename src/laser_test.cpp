#include <Arduino.h>

/*
  Laser + LDR Gate Test
  Tests both LDR receiver modules one at a time.
  Block the laser beam with your hand — Serial Monitor should show TRIGGERED.

  Gate A (Start) → LDR DO → GPIO 34
  Gate B (Stop)  → LDR DO → GPIO 35
*/

#define PIN_GATE_A  34   // Start gate LDR
#define PIN_GATE_B  35   // Stop  gate LDR

const int   pins[2]  = { PIN_GATE_A, PIN_GATE_B };
const char* names[2] = {
  "GATE A  (Start  GPIO34)",
  "GATE B  (Stop   GPIO35)"
};

bool lastState[2] = { HIGH, HIGH };

void setup() {
  Serial.begin(115200);
  delay(500);

  // LDR DO is push-pull — no pullup needed, but doesn't hurt
  pinMode(PIN_GATE_A, INPUT);
  pinMode(PIN_GATE_B, INPUT);

  Serial.println("\n========================================");
  Serial.println("  LASER + LDR GATE TEST");
  Serial.println("========================================");
  Serial.println("Make sure laser is aimed at LDR module.");
  Serial.println("Block the beam with your hand to test.");
  Serial.println("----------------------------------------");
  Serial.println("Trimmer on LDR: turn until DO LED is ON");
  Serial.println("when laser hits it, OFF when blocked.");
  Serial.println("----------------------------------------\n");

  for (int i = 0; i < 2; i++) {
    bool state = digitalRead(pins[i]);
    lastState[i] = state;
    Serial.printf("%s  →  %s\n",
      names[i],
      state == HIGH ? "*** BEAM BROKEN" : "clear (laser hitting LDR)");
  }
  Serial.println();
}

void loop() {
  for (int i = 0; i < 2; i++) {
    bool state = digitalRead(pins[i]);

    if (state != lastState[i]) {
      lastState[i] = state;

      if (state == HIGH) {
        Serial.printf("✅  BEAM BROKEN  →  %s\n", names[i]);
      } else {
        Serial.printf("⬜  beam clear   →  %s\n", names[i]);
      }
    }
  }
  delay(20);
}