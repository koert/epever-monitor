#include "web.h"
#include <ArduinoJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include <atomic>
#include <mutex>
#include "dashboard.h"
#include "history.h"

// WebSocket /ws messages are JSON with a "type" field:
//   server -> page: {"type":"status",...}   after every poll
//                   {"type":"settings",...} after every settings read
//                   {"type":"modeResult","ok":..,"message":".."} after a profile switch
//   page -> server: "refreshSettings"       asks loop() to re-read settings
//                   "setMode:<profile id>"  asks loop() to write a charge profile
namespace {

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
// Latest readings, written by loop() and read by the web server task. Only
// copied under the lock; JSON is built from the copy, so "ageMs" is computed
// at request time and shows when loop() has stopped publishing.
std::mutex dataLock;
EpeverData lastData;
EpeverSettings lastSettings;
std::atomic<bool> settingsRequested{false};
std::atomic<int> profileRequested{-1};

String statusJson(const EpeverData &d);
String settingsJson(const EpeverSettings &s);

String currentStatusJson() {
  EpeverData d;
  {
    std::lock_guard<std::mutex> guard(dataLock);
    d = lastData;
  }
  return statusJson(d);
}

String currentSettingsJson() {
  EpeverSettings st;
  {
    std::lock_guard<std::mutex> guard(dataLock);
    st = lastSettings;
  }
  return settingsJson(st);
}

String statusJson(const EpeverData &d) {
  JsonDocument doc;
  doc["type"] = "status";
  doc["valid"] = d.valid;
  doc["error"] = d.lastError;
  doc["ageMs"] = d.updatedMs ? millis() - d.updatedMs : -1;

  JsonObject pv = doc["pv"].to<JsonObject>();
  pv["v"] = d.pvVoltage;
  pv["a"] = d.pvCurrent;
  pv["w"] = d.pvPower;

  JsonObject bat = doc["battery"].to<JsonObject>();
  bat["v"] = d.batteryVoltage;
  bat["a"] = d.chargeCurrent;
  bat["w"] = d.chargePower;
  bat["soc"] = d.batterySoc;
  bat["temp"] = d.batteryTemp;
  bat["state"] = epeverBatteryState(d.batteryStatus);
  bat["charging"] = epeverChargingState(d.chargingStatus);

  JsonObject load = doc["load"].to<JsonObject>();
  load["v"] = d.loadVoltage;
  load["a"] = d.loadCurrent;
  load["w"] = d.loadPower;

  doc["deviceTemp"] = d.deviceTemp;

  String out;
  serializeJson(doc, out);
  return out;
}

// Optional registers: emit null when unsupported (-1).
void putOptional(JsonDocument &doc, const char *key, int32_t v) {
  if (v < 0) doc[key] = nullptr;
  else doc[key] = v;
}

String settingsJson(const EpeverSettings &s) {
  JsonDocument doc;
  doc["type"] = "settings";
  doc["valid"] = s.valid;
  doc["error"] = s.lastError;
  doc["ageMs"] = s.readMs ? millis() - s.readMs : -1;
  if (s.valid) {
    doc["batteryType"] = s.batteryType;
    doc["capacityAh"] = s.batteryCapacityAh;
    doc["tempCompensation"] = s.tempCompensation;
    doc["overVoltageDisconnect"] = s.overVoltageDisconnect;
    doc["chargingLimit"] = s.chargingLimit;
    doc["overVoltageReconnect"] = s.overVoltageReconnect;
    doc["equalizeVoltage"] = s.equalizeVoltage;
    doc["boostVoltage"] = s.boostVoltage;
    doc["floatVoltage"] = s.floatVoltage;
    doc["boostReconnect"] = s.boostReconnect;
    doc["lowVoltageReconnect"] = s.lowVoltageReconnect;
    doc["underVoltageWarningReconnect"] = s.underVoltageWarningReconnect;
    doc["underVoltageWarning"] = s.underVoltageWarning;
    doc["lowVoltageDisconnect"] = s.lowVoltageDisconnect;
    doc["dischargingLimit"] = s.dischargingLimit;
    putOptional(doc, "loadControlMode", s.loadControlMode);
    putOptional(doc, "ratedVoltageCode", s.ratedVoltageCode);
    putOptional(doc, "equalizeDurationMin", s.equalizeDurationMin);
    putOptional(doc, "boostDurationMin", s.boostDurationMin);
    putOptional(doc, "batteryManagementMode", s.batteryManagementMode);
    int match = epeverMatchProfile(s);
    if (match >= 0) doc["mode"] = CHARGE_PROFILES[match].id;
    else doc["mode"] = nullptr;
  }
  JsonArray profiles = doc["profiles"].to<JsonArray>();
  for (const ChargeProfile &p : CHARGE_PROFILES) {
    JsonObject o = profiles.add<JsonObject>();
    o["id"] = p.id;
    o["name"] = p.name;
    o["equalize"] = p.equalize / 100.0;
    o["boost"] = p.boost / 100.0;
    o["float"] = p.floatV / 100.0;
    o["boostReconnect"] = p.boostReconnect / 100.0;
    o["boostDurationMin"] = p.boostDurationMin;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

void onWsEvent(AsyncWebSocket *, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *payload, size_t len) {
  if (type == WS_EVT_CONNECT) {
    // show data immediately
    client->text(currentStatusJson());
    client->text(currentSettingsJson());
  } else if (type == WS_EVT_DATA) {
    auto *info = static_cast<AwsFrameInfo *>(arg);
    if (!info->final || info->index != 0 || info->opcode != WS_TEXT || len > 64) return;
    String cmd(reinterpret_cast<const char *>(payload), len);
    if (cmd == "refreshSettings") {
      settingsRequested = true;
    } else if (cmd.startsWith("setMode:")) {
      String id = cmd.substring(8);
      for (size_t i = 0; i < CHARGE_PROFILE_COUNT; i++) {
        if (id == CHARGE_PROFILES[i].id) profileRequested = static_cast<int>(i);
      }
    }
  }
}

// JSON reply that clients and proxies must not cache.
void sendJson(AsyncWebServerRequest *req, const String &json) {
  AsyncWebServerResponse *res = req->beginResponse(200, "application/json", json);
  res->addHeader("Cache-Control", "no-store");
  req->send(res);
}

}  // namespace

void webBegin(const char *ssid, const char *password) {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);
  // A van needs only a few metres of range; lower TX power saves battery and
  // avoids the brown-outs/instability some small S3 boards show at full power.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  Serial.printf("AP \"%s\" up, dashboard at http://%s\n", ssid, WiFi.softAPIP().toString().c_str());

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
    req->send(200, "text/html", DASHBOARD_HTML);
  });
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *req) {
    sendJson(req, currentStatusJson());
  });
  server.on("/api/settings", HTTP_GET, [](AsyncWebServerRequest *req) {
    sendJson(req, currentSettingsJson());
  });
  server.on("/api/history", HTTP_GET, [](AsyncWebServerRequest *req) {
    sendJson(req, historyJson());
  });
  server.onNotFound([](AsyncWebServerRequest *req) { req->redirect("/"); });

  server.begin();
}

void webPublish(const EpeverData &data) {
  {
    std::lock_guard<std::mutex> guard(dataLock);
    lastData = data;
  }
  ws.textAll(statusJson(data));
}

void webPublishSettings(const EpeverSettings &settings) {
  {
    std::lock_guard<std::mutex> guard(dataLock);
    lastSettings = settings;
  }
  ws.textAll(settingsJson(settings));
}

bool webTakeSettingsRequest() {
  return settingsRequested.exchange(false);
}

int webTakeProfileRequest() {
  return profileRequested.exchange(-1);
}

void webPublishModeResult(bool ok, const String &message) {
  JsonDocument doc;
  doc["type"] = "modeResult";
  doc["ok"] = ok;
  doc["message"] = message;
  String out;
  serializeJson(doc, out);
  ws.textAll(out);
}

void webLoop() {
  ws.cleanupClients();
}
