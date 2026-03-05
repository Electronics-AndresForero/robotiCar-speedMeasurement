/*
  IR-08H Sensor Test — reads all 4 sensors and prints to Serial
*/
#include <Arduino.h>

/*
  Upload this as your main.cpp, open Serial Monitor at 115200 baud
  Block each sensor by hand to verify it triggers
*/

#define PIN_FLAT_START  34
#define PIN_FLAT_STOP   35
#define PIN_INCL_START  32
#define PIN_INCL_STOP   33

// Store last known state to only print on CHANGE
bool lastState[4] = {HIGH, HIGH, HIGH, HIGH};

const int  pins[4]  = {PIN_FLAT_START, PIN_FLAT_STOP, PIN_INCL_START, PIN_INCL_STOP};
const char* names[4] = {"IR-A  (Flat  START  GPIO34)",
                         "IR-B  (Flat  STOP   GPIO35)",
                         "IR-C  (Incline START GPIO32)",
                         "IR-D  (Incline STOP  GPIO33)"};

void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i = 0; i < 4; i++) {
    pinMode(pins[i], INPUT_PULLUP);
  }

  Serial.println("\n========================================");
  Serial.println("  IR-08H SENSOR TEST");
  Serial.println("========================================");
  Serial.println("Block each sensor beam with your hand.");
  Serial.println("You should see TRIGGERED / CLEAR below.");
  Serial.println("----------------------------------------\n");

  // Print initial state of all 4 sensors
  for (int i = 0; i < 4; i++) {
    bool state = digitalRead(pins[i]);
    lastState[i] = state;
    Serial.printf("%s  →  %s\n", names[i], state == LOW ? "TRIGGERED" : "clear");
  }
  Serial.println();
}

void loop() {
  for (int i = 0; i < 4; i++) {
    bool state = digitalRead(pins[i]);

    if (state != lastState[i]) {          // only print when state changes
      lastState[i] = state;

      if (state == LOW) {
        Serial.printf("✅  TRIGGERED  →  %s\n", names[i]);
      } else {
        Serial.printf("⬜  clear      →  %s\n", names[i]);
      }
    }
  }
  delay(20);  // debounce / reduce noise
}