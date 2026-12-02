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

namespace {

// Reads one optional holding register; returns -1 if the controller rejects it.
int32_t readOptional(uint16_t reg) {
  if (node.readHoldingRegisters(reg, 1) != node.ku8MBSuccess) return -1;
  return node.getResponseBuffer(0);
}

}  // namespace

bool epeverReadSettings(EpeverSettings &s) {
  // 0x9000..0x900E: battery type, capacity, temperature compensation, voltage thresholds
  uint8_t r = node.readHoldingRegisters(0x9000, 15);
  if (r != node.ku8MBSuccess) {
    s.valid = false;
    s.lastError = r;
    return false;
  }
  s.batteryType = node.getResponseBuffer(0);
  s.batteryCapacityAh = node.getResponseBuffer(1);
  s.tempCompensation = u16(2);
  s.overVoltageDisconnect = u16(3);
  s.chargingLimit = u16(4);
  s.overVoltageReconnect = u16(5);
  s.equalizeVoltage = u16(6);
  s.boostVoltage = u16(7);
  s.floatVoltage = u16(8);
  s.boostReconnect = u16(9);
  s.lowVoltageReconnect = u16(10);
  s.underVoltageWarningReconnect = u16(11);
  s.underVoltageWarning = u16(12);
  s.lowVoltageDisconnect = u16(13);
  s.dischargingLimit = u16(14);

  // Registers not every model has: read one by one so a rejection only
  // blanks that field.
  s.loadControlMode = readOptional(0x903D);
  s.ratedVoltageCode = readOptional(0x9067);
  s.equalizeDurationMin = readOptional(0x906B);
  s.boostDurationMin = readOptional(0x906C);
  s.batteryManagementMode = readOptional(0x9070);

  s.valid = true;
  s.lastError = 0;
  s.readMs = millis();
  return true;
}

namespace {

// Indices into the 0x9000..0x900E block
enum : uint8_t {
  R_BATTERY_TYPE = 0, R_CAPACITY, R_TEMP_COMP, R_OVER_VOLT_DISC, R_CHARGING_LIMIT,
  R_OVER_VOLT_RECON, R_EQUALIZE, R_BOOST, R_FLOAT, R_BOOST_RECON, R_LOW_VOLT_RECON,
  R_UNDER_VOLT_WARN_RECON, R_UNDER_VOLT_WARN, R_LOW_VOLT_DISC, R_DISCHARGING_LIMIT,
  R_BLOCK_LEN
};
constexpr uint16_t REG_BOOST_DURATION = 0x906C;

String hexError(uint8_t r) {
  char buf[8];
  snprintf(buf, sizeof(buf), "0x%02X", r);
  return buf;
}

// Epever's rules for user-defined voltage parameters (Tracer manual).
bool checkVoltageOrder(const uint16_t *r, String &why) {
  struct Rule { uint8_t a; bool strict; uint8_t b; const char *text; };
  static const Rule rules[] = {
    {R_OVER_VOLT_DISC, true,  R_CHARGING_LIMIT,  "over-voltage disconnect > charging limit"},
    {R_CHARGING_LIMIT, false, R_EQUALIZE,        "charging limit >= equalize"},
    {R_EQUALIZE,       false, R_BOOST,           "equalize >= boost"},
    {R_BOOST,          false, R_FLOAT,           "boost >= float"},
    {R_FLOAT,          true,  R_BOOST_RECON,     "float > boost reconnect"},
    {R_OVER_VOLT_DISC, true,  R_OVER_VOLT_RECON, "over-voltage disconnect > over-voltage reconnect"},
    {R_BOOST_RECON,    true,  R_LOW_VOLT_RECON,  "boost reconnect > low-voltage reconnect"},
    {R_LOW_VOLT_RECON, true,  R_LOW_VOLT_DISC,   "low-voltage reconnect > low-voltage disconnect"},
    {R_LOW_VOLT_DISC,  false, R_DISCHARGING_LIMIT, "low-voltage disconnect >= discharging limit"},
    {R_UNDER_VOLT_WARN_RECON, true, R_UNDER_VOLT_WARN, "under-voltage warning reconnect > under-voltage warning"},
    {R_UNDER_VOLT_WARN, false, R_DISCHARGING_LIMIT, "under-voltage warning >= discharging limit"},
  };
  for (const Rule &rule : rules) {
    bool ok = rule.strict ? r[rule.a] > r[rule.b] : r[rule.a] >= r[rule.b];
    if (!ok) {
      why = String("rule broken: ") + rule.text;
      return false;
    }
  }
  return true;
}

bool readBlock(uint16_t *r, uint8_t &err) {
  err = node.readHoldingRegisters(0x9000, R_BLOCK_LEN);
  if (err != node.ku8MBSuccess) return false;
  for (uint8_t i = 0; i < R_BLOCK_LEN; i++) r[i] = node.getResponseBuffer(i);
  return true;
}

}  // namespace

bool epeverApplyChargeProfile(const ChargeProfile &p, String &msg) {
  uint16_t r[R_BLOCK_LEN];
  uint8_t err;

  if (!readBlock(r, err)) {
    msg = "Could not read current settings (Modbus error " + hexError(err) + "). Nothing changed.";
    return false;
  }
  if (r[R_BATTERY_TYPE] != 0) {
    msg = "Battery type on the controller is not \"User\", so it ignores custom voltages. "
          "Set the battery type to User first. Nothing changed.";
    return false;
  }

  const uint16_t target[4] = {p.equalize, p.boost, p.floatV, p.boostReconnect};
  for (uint8_t k = 0; k < 4; k++) {
    uint16_t cur = r[R_EQUALIZE + k];
    // Guard against a controller storing voltages on another scale (e.g. 12 V
    // values on a 24 V system): the profile must be close to what's there now.
    if (abs(static_cast<int>(cur) - static_cast<int>(target[k])) * 100 > target[k] * 15) {
      msg = "Current controller voltages differ more than 15% from the profile "
            "(possibly a different voltage scale). Nothing changed.";
      return false;
    }
    r[R_EQUALIZE + k] = target[k];
  }

  String why;
  if (!checkVoltageOrder(r, why)) {
    msg = "Profile rejected, " + why + ". Nothing changed.";
    return false;
  }

  for (uint8_t i = 0; i < R_BLOCK_LEN; i++) node.setTransmitBuffer(i, r[i]);
  err = node.writeMultipleRegisters(0x9000, R_BLOCK_LEN);
  if (err != node.ku8MBSuccess) {
    msg = "Controller rejected the voltage write (Modbus error " + hexError(err) + ").";
    return false;
  }

  node.setTransmitBuffer(0, p.boostDurationMin);
  err = node.writeMultipleRegisters(REG_BOOST_DURATION, 1);
  if (err != node.ku8MBSuccess) {
    msg = "Voltages written, but the boost duration write failed (Modbus error " + hexError(err) + ").";
    return false;
  }

  // Verify: the controller stores to EEPROM, give it a moment.
  delay(100);
  uint16_t check[R_BLOCK_LEN];
  if (!readBlock(check, err)) {
    msg = "Written, but read-back failed (Modbus error " + hexError(err) + "). Refresh to check.";
    return false;
  }
  if (memcmp(check, r, sizeof(r)) != 0) {
    msg = "Written, but the controller reports different values. Refresh to check.";
    return false;
  }
  err = node.readHoldingRegisters(REG_BOOST_DURATION, 1);
  if (err != node.ku8MBSuccess || node.getResponseBuffer(0) != p.boostDurationMin) {
    msg = "Voltages verified, but the boost duration did not read back correctly.";
    return false;
  }

  msg = String("Switched to ") + p.name + " mode.";
  return true;
}

int epeverMatchProfile(const EpeverSettings &s) {
  if (!s.valid) return -1;
  auto cv = [](float v) { return static_cast<uint16_t>(lroundf(v * 100)); };
  for (size_t i = 0; i < CHARGE_PROFILE_COUNT; i++) {
    const ChargeProfile &p = CHARGE_PROFILES[i];
    if (cv(s.equalizeVoltage) == p.equalize && cv(s.boostVoltage) == p.boost &&
        cv(s.floatVoltage) == p.floatV && cv(s.boostReconnect) == p.boostReconnect &&
        s.boostDurationMin == p.boostDurationMin) {
      return static_cast<int>(i);
    }
  }
  return -1;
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
