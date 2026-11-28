#include "web.h"
#include <ArduinoJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include "dashboard.h"

namespace {

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
String lastJson = "{\"valid\":false}";

String toJson(const EpeverData &d) {
  JsonDocument doc;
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

void onWsEvent(AsyncWebSocket *, AsyncWebSocketClient *client, AwsEventType type,
               void *, uint8_t *, size_t) {
  if (type == WS_EVT_CONNECT) client->text(lastJson);  // show data immediately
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
    req->send(200, "application/json", lastJson);
  });
  server.onNotFound([](AsyncWebServerRequest *req) { req->redirect("/"); });

  server.begin();
}

void webPublish(const EpeverData &data) {
  lastJson = toJson(data);
  ws.textAll(lastJson);
}

void webLoop() {
  ws.cleanupClients();
}
