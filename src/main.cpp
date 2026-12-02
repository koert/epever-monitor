#include <Arduino.h>
#include "epever.h"
#include "history.h"
#include "web.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#warning "include/secrets.h not found, using default AP password from secrets.example.h"
#endif

// Wiring: see CLAUDE.md / docs/esp32-rs485-wiring.svg
constexpr int PIN_RS485_TX = 5;      // -> module TXD (this module labels from the ESP32 side)
constexpr int PIN_RS485_RX = 6;      // <- module RXD
constexpr int PIN_RS485_DE = -1;     // auto-direction module; set to 7 for a MAX3485 with DE/RE
constexpr int STATUS_LED_PIN = 21;   // on-board WS2812

constexpr uint32_t EPEVER_BAUD = 115200;
constexpr uint8_t EPEVER_SLAVE_ID = 1;
constexpr uint32_t POLL_INTERVAL_MS = 2000;
constexpr uint32_t SETTINGS_RETRY_MS = 30000;  // until the first settings read succeeds

EpeverData data;
EpeverSettings settings;

static void setLed(uint8_t r, uint8_t g, uint8_t b) {
  rgbLedWrite(STATUS_LED_PIN, r, g, b);
}

void setup() {
  Serial.begin(115200);  // USB CDC
  setLed(0, 0, 8);       // dim blue: booted

  epeverBegin(PIN_RS485_RX, PIN_RS485_TX, PIN_RS485_DE, EPEVER_BAUD, EPEVER_SLAVE_ID);
  webBegin(AP_SSID, AP_PASSWORD);
}

void loop() {
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll >= POLL_INTERVAL_MS) {
    lastPoll = millis();
    if (epeverPoll(data)) {
      Serial.printf("PV %.2f V %.0f W | battery %.2f V %u%% | load %.0f W\n",
                    data.pvVoltage, data.pvPower, data.batteryVoltage, data.batterySoc, data.loadPower);
      setLed(0, 8, 0);  // green: controller answered
    } else {
      // 0xE2 = timeout: check wiring, swap A/B, check baud rate
      Serial.printf("Modbus error 0x%02X\n", data.lastError);
      setLed(8, 0, 0);  // red: no answer
    }
    historyUpdate(data.valid, data.chargePower);
    webPublish(data);
  }

  // Control parameters rarely change: read them once the controller answers,
  // and again whenever the Settings tab asks for a refresh.
  static uint32_t lastSettingsTry = 0;
  bool readSettings = webTakeSettingsRequest();
  if (!settings.valid && data.valid &&
      (lastSettingsTry == 0 || millis() - lastSettingsTry >= SETTINGS_RETRY_MS)) {
    readSettings = true;
  }
  // Charge profile switch requested from the Settings tab.
  int profile = webTakeProfileRequest();
  if (profile >= 0) {
    String message;
    bool ok = epeverApplyChargeProfile(CHARGE_PROFILES[profile], message);
    Serial.printf("Charge profile %s: %s\n", CHARGE_PROFILES[profile].id, message.c_str());
    webPublishModeResult(ok, message);
    readSettings = true;  // show what the controller has now
  }

  if (readSettings) {
    lastSettingsTry = millis();
    if (!epeverReadSettings(settings)) {
      Serial.printf("Settings read error 0x%02X\n", settings.lastError);
    }
    webPublishSettings(settings);
  }

  webLoop();
  delay(10);
}
