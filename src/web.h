#pragma once
#include "epever.h"

// Starts the WiFi access point and the HTTP/WebSocket server.
void webBegin(const char *ssid, const char *password);

// Sends the latest reading to all connected WebSocket clients and keeps
// it for /api/status. Call from loop() after each poll.
void webPublish(const EpeverData &data);

// Housekeeping (drops stale WebSocket clients). Call regularly from loop().
void webLoop();
