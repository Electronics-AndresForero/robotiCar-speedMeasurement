#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>

// ── WiFi Access Point ────────────────────────────
const char* AP_SSID = "CarRacer";
const char* AP_PASS = "race1234";

// ── Sensor pins ──────────────────────────────────
#define PIN_FLAT_START   34
#define PIN_FLAT_STOP    35
#define PIN_INCL_START   32
#define PIN_INCL_STOP    33

// ── Measurement distance (cm) ─────────────────────
#define DISTANCE_CM  50.0

// ── Leaderboard ───────────────────────────────────
#define MAX_ENTRIES 20

struct RaceEntry {
  String name;
  float flatSpeed;    // cm/s
  float inclineSpeed; // cm/s
  String timestamp;
};

RaceEntry leaderboard[MAX_ENTRIES];
int entryCount = 0;
String pendingName = "Student";

// ── Timing state ─────────────────────────────────
volatile unsigned long flatStartTime  = 0;
volatile unsigned long inclineStartTime = 0;
volatile bool flatDone    = false;
volatile bool inclineDone = false;
volatile float lastFlatSpeed    = 0;
volatile float lastInclineSpeed = 0;

bool runPending = false; // both sections completed = new run ready

AsyncWebServer server(80);

// ── Interrupt handlers ────────────────────────────
void IRAM_ATTR onFlatStart() {
  flatStartTime = micros();
  flatDone = false;
}

void IRAM_ATTR onFlatStop() {
  if (flatStartTime > 0) {
    unsigned long elapsed = micros() - flatStartTime;
    if (elapsed > 50000) { // ignore triggers < 50ms (noise)
      lastFlatSpeed = (DISTANCE_CM / elapsed) * 1000000.0;
      flatDone = true;
      flatStartTime = 0;
    }
  }
}

void IRAM_ATTR onInclineStart() {
  inclineStartTime = micros();
  inclineDone = false;
}

void IRAM_ATTR onInclineStop() {
  if (inclineStartTime > 0) {
    unsigned long elapsed = micros() - inclineStartTime;
    if (elapsed > 50000) {
      lastInclineSpeed = (DISTANCE_CM / elapsed) * 1000000.0;
      inclineDone = true;
      inclineStartTime = 0;
    }
  }
}

// ── Save run to leaderboard ───────────────────────
void saveRun() {
  if (entryCount >= MAX_ENTRIES) {
    // Shift array to remove oldest
    for (int i = 0; i < MAX_ENTRIES - 1; i++)
      leaderboard[i] = leaderboard[i + 1];
    entryCount = MAX_ENTRIES - 1;
  }
  leaderboard[entryCount].name         = pendingName;
  leaderboard[entryCount].flatSpeed    = lastFlatSpeed;
  leaderboard[entryCount].inclineSpeed = lastInclineSpeed;
  entryCount++;
  Serial.printf("Run saved: %s | Flat: %.1f cm/s | Incline: %.1f cm/s\n",
    pendingName.c_str(), lastFlatSpeed, lastInclineSpeed);
}

// ── Build leaderboard JSON ────────────────────────
String buildLeaderboardJSON() {
  String json = "[";
  // Sort by flat speed descending (simple bubble sort)
  RaceEntry sorted[MAX_ENTRIES];
  for (int i = 0; i < entryCount; i++) sorted[i] = leaderboard[i];
  for (int i = 0; i < entryCount - 1; i++)
    for (int j = 0; j < entryCount - i - 1; j++)
      if (sorted[j].flatSpeed < sorted[j+1].flatSpeed) {
        RaceEntry tmp = sorted[j]; sorted[j] = sorted[j+1]; sorted[j+1] = tmp;
      }
  for (int i = 0; i < entryCount; i++) {
    if (i > 0) json += ",";
    json += "{\"name\":\""  + sorted[i].name + "\",";
    json += "\"flat\":"   + String(sorted[i].flatSpeed,    1) + ",";
    json += "\"incline\":" + String(sorted[i].inclineSpeed, 1) + "}";
  }
  json += "]";
  return json;
}

// ── Setup ─────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // Start SPIFFS (serves dashboard HTML)
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS failed!");
    return;
  }

  // Sensor pins — INPUT_PULLUP (FC-51 OUT is active LOW)
  pinMode(PIN_FLAT_START,  INPUT_PULLUP);
  pinMode(PIN_FLAT_STOP,   INPUT_PULLUP);
  pinMode(PIN_INCL_START,  INPUT_PULLUP);
  pinMode(PIN_INCL_STOP,   INPUT_PULLUP);

  // Attach interrupts — trigger on FALLING (beam breaks = LOW)
  attachInterrupt(digitalPinToInterrupt(PIN_FLAT_START),  onFlatStart,   FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_FLAT_STOP),   onFlatStop,    FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_INCL_START),  onInclineStart,FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_INCL_STOP),   onInclineStop, FALLING);

  // Start WiFi Access Point
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.printf("WiFi started: %s\n", AP_SSID);
  Serial.printf("Dashboard: http://%s\n", WiFi.softAPIP().toString().c_str());

  // ── Web server routes ─────────────────────────────

  // Serve dashboard HTML
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(SPIFFS, "/index.html", "text/html");
  });

  // Set student name before run
  server.on("/setname", HTTP_GET, [](AsyncWebServerRequest* req) {
    if (req->hasParam("name")) {
      pendingName = req->getParam("name")->value();
      // Reset state for new run
      flatDone = false; inclineDone = false;
      flatStartTime = 0; inclineStartTime = 0;
      runPending = false;
      Serial.printf("Ready for: %s\n", pendingName.c_str());
    }
    req->send(200, "text/plain", "OK");
  });

  // Get live status (current speeds + whether run is complete)
  server.on("/status", HTTP_GET, [](AsyncWebServerRequest* req) {
    String json = "{";
    json += "\"flatDone\":"    + String(flatDone    ? "true" : "false") + ",";
    json += "\"inclineDone\":" + String(inclineDone ? "true" : "false") + ",";
    json += "\"flatSpeed\":"    + String(lastFlatSpeed,    1) + ",";
    json += "\"inclineSpeed\":" + String(lastInclineSpeed, 1) + ",";
    json += "\"runPending\":"   + String(runPending ? "true" : "false") + ",";
    json += "\"name\":\""        + pendingName + "\"";
    json += "}";
    req->send(200, "application/json", json);
  });

  // Save current run to leaderboard
  server.on("/save", HTTP_GET, [](AsyncWebServerRequest* req) {
    if (flatDone && inclineDone) saveRun();
    req->send(200, "text/plain", "Saved");
  });

  // Get leaderboard JSON
  server.on("/leaderboard", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(200, "application/json", buildLeaderboardJSON());
  });

  // Clear leaderboard
  server.on("/clear", HTTP_GET, [](AsyncWebServerRequest* req) {
    entryCount = 0;
    req->send(200, "text/plain", "Cleared");
  });

  server.begin();
  Serial.println("Server started. Connect to WiFi: CarRacer / race1234");
}

// ── Loop ──────────────────────────────────────────
void loop() {
  // Detect when both sections complete → mark run as pending save
  if (flatDone && inclineDone && !runPending) {
    runPending = true;
    Serial.printf("Run complete! Flat: %.1f cm/s | Incline: %.1f cm/s\n",
      lastFlatSpeed, lastInclineSpeed);
  }
  delay(10);
}