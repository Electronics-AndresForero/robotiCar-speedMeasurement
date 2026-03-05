#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>

/*
  VERSION 1 — BUTTON START
  
  Layout:
  [BUTTON] → student presses at release
  [Gate B] → 50cm from start, ends flat timer / starts incline timer
  [Gate D] → 50cm from Gate B, ends incline timer

  Wiring:
  Button        → GPIO 26 + 10kΩ to GND (or use internal pullup)
  Gate B LDR DO → GPIO 34
  Gate D LDR DO → GPIO 35
  All lasers    → 5V + GND (always on)
  All LDRs      → 3.3V + GND
*/

#define PIN_BUTTON   26
#define PIN_GATE_B   34
#define PIN_GATE_D   35
#define DISTANCE_CM  50.0
#define TIMEOUT_US   5000000  // 5 seconds — run fails if gate not reached
#define MAX_ENTRIES  20

const char* AP_SSID = "CarRacer";
const char* AP_PASS = "race1234";

// ── State machine ─────────────────────────────────
enum State { IDLE, FLAT_RUNNING, INCLINE_RUNNING, RUN_COMPLETE, RUN_FAILED };
volatile State state = IDLE;

volatile unsigned long flatStartTime    = 0;
volatile unsigned long inclineStartTime = 0;
volatile float lastFlatSpeed    = 0;
volatile float lastInclineSpeed = 0;

// ── Leaderboard ───────────────────────────────────
struct RaceEntry { String name; float flatSpeed; float inclineSpeed; };
RaceEntry leaderboard[MAX_ENTRIES];
int entryCount = 0;
String pendingName = "Student";

AsyncWebServer server(80);

// ── Interrupt: button pressed → start flat timer ──
void IRAM_ATTR onButton() {
  if (state == IDLE) {
    flatStartTime = micros();
    state = FLAT_RUNNING;
  }
}

// ── Interrupt: Gate B broken → end flat, start incline
void IRAM_ATTR onGateB() {
  if (state == FLAT_RUNNING) {
    unsigned long now = micros();
    unsigned long elapsed = now - flatStartTime;
    if (elapsed > 50000) {
      lastFlatSpeed    = (DISTANCE_CM / elapsed) * 1000000.0;
      inclineStartTime = now;
      state = INCLINE_RUNNING;
    }
  }
}

// ── Interrupt: Gate D broken → end incline ────────
void IRAM_ATTR onGateD() {
  if (state == INCLINE_RUNNING) {
    unsigned long elapsed = micros() - inclineStartTime;
    if (elapsed > 50000) {
      lastInclineSpeed = (DISTANCE_CM / elapsed) * 1000000.0;
      state = RUN_COMPLETE;
    }
  }
}

// ── Leaderboard helpers ───────────────────────────
void saveRun() {
  if (entryCount >= MAX_ENTRIES) {
    for (int i = 0; i < MAX_ENTRIES - 1; i++) leaderboard[i] = leaderboard[i+1];
    entryCount = MAX_ENTRIES - 1;
  }
  leaderboard[entryCount++] = { pendingName, lastFlatSpeed, lastInclineSpeed };
  Serial.printf("Saved: %s | Flat: %.1f cm/s | Incline: %.1f cm/s\n",
    pendingName.c_str(), lastFlatSpeed, lastInclineSpeed);
}

String buildLeaderboardJSON() {
  RaceEntry sorted[MAX_ENTRIES];
  for (int i = 0; i < entryCount; i++) sorted[i] = leaderboard[i];
  for (int i = 0; i < entryCount - 1; i++)
    for (int j = 0; j < entryCount - i - 1; j++)
      if (sorted[j].flatSpeed < sorted[j+1].flatSpeed) {
        RaceEntry tmp = sorted[j]; sorted[j] = sorted[j+1]; sorted[j+1] = tmp;
      }
  String json = "[";
  for (int i = 0; i < entryCount; i++) {
    if (i > 0) json += ",";
    json += "{\"name\":\"" + sorted[i].name + "\","
          + "\"flat\":"    + String(sorted[i].flatSpeed, 1)    + ","
          + "\"incline\":" + String(sorted[i].inclineSpeed, 1) + "}";
  }
  return json + "]";
}

String buildStatusJSON() {
  String st;
  switch (state) {
    case IDLE:             st = "idle";     break;
    case FLAT_RUNNING:     st = "flat";     break;
    case INCLINE_RUNNING:  st = "incline";  break;
    case RUN_COMPLETE:     st = "complete"; break;
    case RUN_FAILED:       st = "failed";   break;
  }
  return "{\"state\":\"" + st + "\","
       + "\"flatSpeed\":"    + String(lastFlatSpeed, 1)    + ","
       + "\"inclineSpeed\":" + String(lastInclineSpeed, 1) + ","
       + "\"name\":\""       + pendingName + "\"}";
}

// ── Setup ─────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  if (!SPIFFS.begin(true)) { Serial.println("SPIFFS failed"); return; }

  pinMode(PIN_BUTTON, INPUT_PULLUP);  // button pulls to GND when pressed
  pinMode(PIN_GATE_B, INPUT);
  pinMode(PIN_GATE_D, INPUT);

  // Button: FALLING (pulled LOW when pressed)
  // LDR gates: RISING (DO goes HIGH when beam broken)
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onButton,  FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_GATE_B), onGateB,   RISING);
  attachInterrupt(digitalPinToInterrupt(PIN_GATE_D), onGateD,   RISING);

  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.printf("WiFi: %s | Dashboard: http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  server.on("/",           HTTP_GET, [](AsyncWebServerRequest* r){ r->send(SPIFFS, "/index.html", "text/html"); });
  server.on("/status",     HTTP_GET, [](AsyncWebServerRequest* r){ r->send(200, "application/json", buildStatusJSON()); });
  server.on("/leaderboard",HTTP_GET, [](AsyncWebServerRequest* r){ r->send(200, "application/json", buildLeaderboardJSON()); });
  server.on("/save",       HTTP_GET, [](AsyncWebServerRequest* r){ if (state == RUN_COMPLETE) saveRun(); r->send(200, "text/plain", "OK"); });
  server.on("/clear",      HTTP_GET, [](AsyncWebServerRequest* r){ entryCount = 0; r->send(200, "text/plain", "OK"); });
  server.on("/setname",    HTTP_GET, [](AsyncWebServerRequest* r){
    if (r->hasParam("name")) pendingName = r->getParam("name")->value();
    state = IDLE;
    lastFlatSpeed = 0; lastInclineSpeed = 0;
    r->send(200, "text/plain", "OK");
  });

  server.begin();
  Serial.println("Ready. Enter name on dashboard → press button → release car.");
}

// ── Loop ──────────────────────────────────────────
void loop() {
  // Timeout check — if car gets stuck mid-run
  if (state == FLAT_RUNNING && (micros() - flatStartTime) > TIMEOUT_US) {
    state = RUN_FAILED;
    Serial.println("Run FAILED — Gate B not reached in time.");
  }
  if (state == INCLINE_RUNNING && (micros() - inclineStartTime) > TIMEOUT_US) {
    state = RUN_FAILED;
    Serial.println("Run FAILED — Gate D not reached in time.");
  }
  delay(10);
}