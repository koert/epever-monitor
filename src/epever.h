#pragma once
#include <Arduino.h>

struct EpeverData {
  bool valid = false;         // last poll succeeded completely
  uint32_t updatedMs = 0;     // millis() of last successful poll
  uint8_t lastError = 0;      // ModbusMaster result code of last failure

  float pvVoltage = 0, pvCurrent = 0, pvPower = 0;
  float batteryVoltage = 0, chargeCurrent = 0, chargePower = 0;
  float loadVoltage = 0, loadCurrent = 0, loadPower = 0;
  float batteryTemp = 0, deviceTemp = 0;
  uint8_t batterySoc = 0;          // %
  uint16_t batteryStatus = 0;      // register 0x3200
  uint16_t chargingStatus = 0;     // register 0x3201
};

// dePin: GPIO driving the transceiver's DE + /RE (HIGH = transmit), or -1 for an
// auto-direction module.
void epeverBegin(int rxPin, int txPin, int dePin, uint32_t baud, uint8_t slaveId);

// Polls all real-time registers. Returns true on success; `out` is updated
// field by field, so on failure it keeps the last known values with valid=false.
bool epeverPoll(EpeverData &out);

const char *epeverChargingState(uint16_t chargingStatus);
const char *epeverBatteryState(uint16_t batteryStatus);
