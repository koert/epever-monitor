#pragma once
#include "epever.h"

// Starts the WiFi access point and the HTTP/WebSocket server.
void webBegin(const char *ssid, const char *password);

// Sends the latest reading to all connected WebSocket clients and keeps
// it for /api/status. Call from loop() after each poll.
void webPublish(const EpeverData &data);

// Same for the control parameters (/api/settings).
void webPublishSettings(const EpeverSettings &settings);

// True once after a page asked for the settings to be re-read. Modbus runs
// only in loop(), so the web handlers just raise this flag.
bool webTakeSettingsRequest();

// Index into CHARGE_PROFILES a page asked to switch to (once), or -1.
int webTakeProfileRequest();

// Tells all pages the outcome of a profile switch.
void webPublishModeResult(bool ok, const String &message);

// Housekeeping (drops stale WebSocket clients). Call regularly from loop().
void webLoop();
