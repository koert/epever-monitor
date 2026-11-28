#include <Arduino.h>
#include <ModbusMaster.h>

// Wiring: see CLAUDE.md / docs/esp32-max3485-wiring.svg
constexpr int PIN_RS485_TX = 5;   // -> MAX3485 DI
constexpr int PIN_RS485_RX = 6;   // <- MAX3485 RO
constexpr int PIN_RS485_DE = 7;   // -> MAX3485 DE + /RE (HIGH = transmit)
constexpr int STATUS_LED_PIN = 21;  // on-board WS2812

constexpr uint32_t EPEVER_BAUD = 115200;
constexpr uint8_t  EPEVER_SLAVE_ID = 1;

// Epever real-time data (input registers, function 0x04), values x100
constexpr uint16_t REG_PV_VOLTAGE      = 0x3100;
constexpr uint16_t REG_BATTERY_VOLTAGE = 0x3104;

ModbusMaster epever;

static void preTransmission()  { digitalWrite(PIN_RS485_DE, HIGH); }
static void postTransmission() { digitalWrite(PIN_RS485_DE, LOW); }

static void setLed(uint8_t r, uint8_t g, uint8_t b) {
  rgbLedWrite(STATUS_LED_PIN, r, g, b);
}

void setup() {
  pinMode(PIN_RS485_DE, OUTPUT);
  digitalWrite(PIN_RS485_DE, LOW);  // receive mode

  Serial.begin(115200);  // USB CDC
  Serial1.begin(EPEVER_BAUD, SERIAL_8N1, PIN_RS485_RX, PIN_RS485_TX);

  epever.begin(EPEVER_SLAVE_ID, Serial1);
  epever.preTransmission(preTransmission);
  epever.postTransmission(postTransmission);

  setLed(0, 0, 8);  // dim blue: booted
  delay(1500);      // give the USB serial monitor time to attach
  Serial.println("Epever monitor starting");
}

void loop() {
  uint8_t result = epever.readInputRegisters(REG_PV_VOLTAGE, 5);
  if (result == epever.ku8MBSuccess) {
    float pv = epever.getResponseBuffer(0) / 100.0f;
    float battery = epever.getResponseBuffer(REG_BATTERY_VOLTAGE - REG_PV_VOLTAGE) / 100.0f;
    Serial.printf("PV %.2f V  battery %.2f V\n", pv, battery);
    setLed(0, 8, 0);  // green: controller answered
  } else {
    // 0xE2 = timeout: check wiring, swap A/B, check baud rate
    Serial.printf("Modbus error 0x%02X\n", result);
    setLed(8, 0, 0);  // red: no answer
  }
  delay(2000);
}
