#pragma once
#include <Arduino.h>
#include "charge_profiles.h"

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

// Control parameters (holding registers, read-only here). Voltages in V.
// Optional fields are -1 when the controller doesn't support the register.
struct EpeverSettings {
  bool valid = false;         // core block 0x9000..0x900E was read
  uint32_t readMs = 0;        // millis() of last successful read
  uint8_t lastError = 0;

  uint16_t batteryType = 0;        // 0x9000
  uint16_t batteryCapacityAh = 0;  // 0x9001
  float tempCompensation = 0;      // 0x9002, mV/°C/2V
  float overVoltageDisconnect = 0, chargingLimit = 0, overVoltageReconnect = 0;
  float equalizeVoltage = 0, boostVoltage = 0, floatVoltage = 0, boostReconnect = 0;
  float lowVoltageReconnect = 0, underVoltageWarningReconnect = 0, underVoltageWarning = 0;
  float lowVoltageDisconnect = 0, dischargingLimit = 0;

  int32_t loadControlMode = -1;     // 0x903D
  int32_t ratedVoltageCode = -1;    // 0x9067
  int32_t equalizeDurationMin = -1; // 0x906B
  int32_t boostDurationMin = -1;    // 0x906C
  int32_t batteryManagementMode = -1;  // 0x9070
};

// Reads the control parameters. Returns false if the core block failed.
bool epeverReadSettings(EpeverSettings &out);

// Writes a charge profile to the controller: re-reads 0x9000..0x900E, replaces
// equalize/boost/float/boost-reconnect, checks Epever's ordering rules, writes
// the whole block, writes the boost duration, then reads back to verify.
// Refuses (without writing) if the battery type isn't "User" or the current
// values are far from the profile (e.g. a controller using a 12 V scale).
// `message` explains the outcome either way.
bool epeverApplyChargeProfile(const ChargeProfile &profile, String &message);

// Index into CHARGE_PROFILES whose values the settings match, or -1.
int epeverMatchProfile(const EpeverSettings &settings);

// dePin: GPIO driving the transceiver's DE + /RE (HIGH = transmit), or -1 for an
// auto-direction module.
void epeverBegin(int rxPin, int txPin, int dePin, uint32_t baud, uint8_t slaveId);

// Polls all real-time registers. Returns true on success; `out` is updated
// field by field, so on failure it keeps the last known values with valid=false.
bool epeverPoll(EpeverData &out);

const char *epeverChargingState(uint16_t chargingStatus);
const char *epeverBatteryState(uint16_t batteryStatus);
