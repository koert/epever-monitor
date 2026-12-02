#pragma once
#include <Arduino.h>

// Charge profiles the Settings tab can switch between. Voltages in 1/100 V
// (the controller's register units), for the 24 V house battery.
// Only these four voltages and the boost duration are changed; all other
// control parameters are written back unchanged.
struct ChargeProfile {
  const char *id;        // used in the WebSocket command "setMode:<id>"
  const char *name;      // shown on the page
  uint16_t equalize;     // 0x9006  MT50 "EquilV"
  uint16_t boost;        // 0x9007  MT50 "RaisV"
  uint16_t floatV;       // 0x9008  MT50 "FloCharg"
  uint16_t boostReconnect;    // 0x9009  MT50 "RaisRcv"
  uint16_t boostDurationMin;  // 0x906C  MT50 "RaisDur"
};

constexpr ChargeProfile CHARGE_PROFILES[] = {
  {"normal",       "Normal",       2760, 2760, 2680, 2640, 60},
  {"conservation", "Conservation", 2650, 2650, 2640, 2630, 10},
};
constexpr size_t CHARGE_PROFILE_COUNT = sizeof(CHARGE_PROFILES) / sizeof(CHARGE_PROFILES[0]);
