#pragma once
#include <Arduino.h>

// Charging power over the last 24 hours: 5-minute averages kept in RAM.
// Empty after a restart (not stored in flash, to avoid wear).

// Call after every poll. valid=false advances time without adding a sample,
// so periods without an answer become gaps.
void historyUpdate(bool valid, float chargePowerW);

// {"bucketSec":300,"ageSec":<s since the newest bucket started>,"watts":[oldest..newest, null = no data]}
// Safe to call from the web server task.
String historyJson();
