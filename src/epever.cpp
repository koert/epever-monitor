#include "epever.h"
#include <ModbusMaster.h>

// Register map: Epever "Tracer-AN/BN Modbus Protocol". Real-time data are
// input registers (function 0x04); most values are scaled x100.
namespace {

ModbusMaster node;
int dePin = -1;

void preTransmission()  { digitalWrite(dePin, HIGH); }
void postTransmission() { digitalWrite(dePin, LOW); }

float u16(uint8_t i)  { return node.getResponseBuffer(i) / 100.0f; }
float s16(uint8_t i)  { return static_cast<int16_t>(node.getResponseBuffer(i)) / 100.0f; }
float u32(uint8_t lo) {
  uint32_t v = node.getResponseBuffer(lo) | (static_cast<uint32_t>(node.getResponseBuffer(lo + 1)) << 16);
  return v / 100.0f;
}

}  // namespace

void epeverBegin(int rxPin, int txPin, int de, uint32_t baud, uint8_t slaveId) {
  dePin = de;
  Serial1.begin(baud, SERIAL_8N1, rxPin, txPin);
  node.begin(slaveId, Serial1);
  if (dePin >= 0) {
    pinMode(dePin, OUTPUT);
    digitalWrite(dePin, LOW);  // receive mode
    node.preTransmission(preTransmission);
    node.postTransmission(postTransmission);
  }
}

bool epeverPoll(EpeverData &d) {
  uint8_t r;

  // 0x3100..0x3107: PV V, PV A, PV W (32-bit), battery V, charge A, charge W (32-bit)
  r = node.readInputRegisters(0x3100, 8);
  if (r != node.ku8MBSuccess) goto fail;
  d.pvVoltage = u16(0);
  d.pvCurrent = u16(1);
  d.pvPower = u32(2);
  d.batteryVoltage = u16(4);
  d.chargeCurrent = u16(5);
  d.chargePower = u32(6);

  // 0x310C..0x3111: load V, load A, load W (32-bit), battery temp, device temp
  r = node.readInputRegisters(0x310C, 6);
  if (r != node.ku8MBSuccess) goto fail;
  d.loadVoltage = u16(0);
  d.loadCurrent = u16(1);
  d.loadPower = u32(2);
  d.batteryTemp = s16(4);
  d.deviceTemp = s16(5);

  // 0x311A: battery state of charge (%)
  r = node.readInputRegisters(0x311A, 1);
  if (r != node.ku8MBSuccess) goto fail;
  d.batterySoc = node.getResponseBuffer(0);

  // 0x3200..0x3201: battery status, charging equipment status
  r = node.readInputRegisters(0x3200, 2);
  if (r != node.ku8MBSuccess) goto fail;
  d.batteryStatus = node.getResponseBuffer(0);
  d.chargingStatus = node.getResponseBuffer(1);

  d.valid = true;
  d.lastError = 0;
  d.updatedMs = millis();
  return true;

fail:
  d.valid = false;
  d.lastError = r;
  return false;
}

const char *epeverChargingState(uint16_t s) {
  switch ((s >> 2) & 0x3) {
    case 0: return "Not charging";
    case 1: return "Float";
    case 2: return "Boost";
    default: return "Equalize";
  }
}

const char *epeverBatteryState(uint16_t s) {
  switch (s & 0xF) {
    case 0: break;
    case 1: return "Overvoltage";
    case 2: return "Undervoltage";
    case 3: return "Low voltage disconnect";
    default: return "Fault";
  }
  switch ((s >> 4) & 0xF) {
    case 1: return "Over temperature";
    case 2: return "Low temperature";
    default: return "Normal";
  }
}
