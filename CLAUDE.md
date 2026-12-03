# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project status

PlatformIO project (Arduino framework) for the Waveshare ESP32-S3-Zero. Live monitoring, a Settings tab showing the controller's control parameters, and a Normal/Conservation charge-mode switch that writes to the controller. No load control yet.

- `src/main.cpp` — pin config, 2 s poll loop, RGB LED status (blue = booted, green = Epever answered, red = Modbus error), serial log.
- `src/epever.{h,cpp}` — Modbus RTU over RS-485: reads input registers `0x3100–0x3107` (PV, battery, charge), `0x310C–0x3111` (load, temperatures), `0x311A` (SOC), `0x3200–0x3201` (battery/charging status) into `EpeverData`. Registers are read in separate blocks because some controllers reject reads spanning unused addresses. `epeverReadSettings()` reads holding registers `0x9000–0x900E` (battery type, capacity, temperature compensation, voltage thresholds) as one block, plus optional `0x903D` (load mode), `0x9067` (rated voltage), `0x906B/0x906C` (equalize/boost minutes), `0x9070` (battery management mode) one at a time — unsupported ones become -1 / JSON `null`.
- `src/web.{h,cpp}` — WiFi AP (TX power reduced to 8.5 dBm), ESPAsyncWebServer: `/` dashboard, `/api/status` and `/api/settings` JSON, `/ws` WebSocket. WS messages carry `"type":"status"` (every poll), `"type":"settings"` (includes `mode` and the `profiles` list) or `"type":"modeResult"`; the page sends `refreshSettings` or `setMode:<profile id>`. Web handlers never call Modbus: they set a flag that `loop()` picks up (`webTakeSettingsRequest()`, `webTakeProfileRequest()`). Settings are read once the controller first answers (retry every 30 s until it works) and on refresh. `webPublish*()` store copies of `EpeverData` / `EpeverSettings` under `dataLock`; `/api/status`, `/api/settings` and new WebSocket clients build JSON from a locked copy, so `ageMs` is computed per request (it keeps growing if polling fails or `loop()` stalls). API replies send `Cache-Control: no-store`. The REST API is deliberately read-only: writes only via the WebSocket.
- `src/charge_profiles.h` — the Normal and Conservation profiles (equalize/boost/float/boost-reconnect voltages in 1/100 V and boost duration, for the 24 V battery; MT50 names EquilV/RaisV/FloCharg/RaisRcv/RaisDur). The page can only send `setMode:<id>`, never raw values.
- `epeverApplyChargeProfile()` — the only code that writes to the controller. Re-reads `0x9000–0x900E`, replaces the 4 voltages, writes the whole block with function 0x10 (Epever expects the block written together), writes `0x906C`, reads back to verify. Refuses without writing if battery type ≠ User (0), if a current value is >15 % from the target (guards against a 12 V-scaled register set), or if Epever's voltage ordering rules would break (`checkVoltageOrder()`). The active mode shown on the page is derived from the controller's values (`epeverMatchProfile()`), not stored on the ESP32.
- `src/history.{h,cpp}` — charging power (`0x3106`) of the last 24 h: 288 five-minute averages in RAM, lost on restart (deliberately not in flash). Failed polls leave gaps. Uses `esp_timer_get_time()` because `millis()` wraps after 49 days; a mutex guards it (loop writes, web task reads). Served at `/api/history` with ages, not timestamps: the ESP32 has no clock, so the page computes local times. The page fetches it on connect and every 60 s and draws an inline-SVG chart.
- `src/dashboard.h` — the phone dashboard (tabs: Monitoring, Settings) as a raw-string HTML page in flash (no filesystem upload needed). Value-to-text maps for battery type, load mode etc. live in its JavaScript.
- `include/secrets.h` (git-ignored) holds `AP_SSID` / `AP_PASSWORD`; copy from `include/secrets.example.h`. Without it the build falls back to the example defaults with a `#warning`.
- Flash usage is ~91 % of the 1.25 MB app slot of `default.csv` (which keeps two slots for OTA). If it runs out: switch partitions (e.g. `huge_app.csv` drops OTA) rather than trimming features blindly.

```bash
pio run                          # build
pio run -t upload                # flash over native USB (from Windows, or WSL with usbipd)
pio device monitor               # USB serial monitor, 115200
pio run -t upload -t monitor     # flash and monitor
```

- `platformio.ini` uses the `esp32-s3-devkitc-1` board profile with overrides (4 MB flash, quad PSRAM `qio_qspi`, USB CDC on boot); platform pinned to `espressif32@8.0.0` (Arduino core 3.3.x).
- `PIN_RGB_LED` is already defined as a macro by the board variant (GPIO48 on the DevKitC) — don't reuse that name; the S3-Zero LED is GPIO21 (`STATUS_LED_PIN`).
- If upload fails because the port keeps re-enumerating, hold BOOT while resetting to enter download mode.
- After flashing from WSL (usbipd), the RTS hard reset often lands the chip in download mode (`boot:0x23 DOWNLOAD` in the ROM log, LED stays dark) — press the RESET button to start the firmware. Serial tools that toggle DTR/RTS do the same, hence `monitor_dtr = 0` / `monitor_rts = 0` in `platformio.ini`.
- Verified on hardware: firmware boots, AP + dashboard work (2026-11-28); Modbus with the real controller works on the soldered board: green LED, dashboard shows correct values (2026-12-02). Charge-mode switch tested by the user and works (reported 2026-12-02). 24 h chart not yet tested on hardware.

## Goal

ESP32 firmware that monitors and controls an Epever solar charge controller installed in a campervan, from a phone over WiFi via a web interface served by the ESP32 itself.

- No router is assumed in the van: the ESP32 must run as a WiFi **Access Point** (dashboard at `http://192.168.4.1`); joining a phone hotspot/campsite WiFi (STA) is optional, alongside AP.
- The device runs 24/7 from the house battery, so idle power consumption matters.
- Approach: custom PlatformIO/Arduino firmware (ModbusMaster + ESPAsyncWebServer + WebSocket live updates, phone-first single-page dashboard). Epever model not yet specified.
- Board: **Waveshare ESP32-S3-Zero** (ESP32-S3FH4R2, 4 MB flash, 2 MB PSRAM). Native USB only (no USB-UART chip): every chip reset drops and re-enumerates the USB port, so a boot loop shows up as repeated Windows connect sounds — hold BOOT while resetting to enter download mode. WSL needs `usbipd` to see the port.

## Hardware interface

The Epever RJ45 "COM" port is **RS-485 Modbus RTU**, not UART — an RS-485 transceiver (3.3 V MAX3485/SP3485, or an auto-direction module) sits between the ESP32 UART and the controller. This build uses an auto-direction TTL-RS485 module (see wiring below).

RJ45 pinout (Tracer AN/BN, Triron, XTRA, LS-B):

![Epever RJ45 COM port pinout](docs/epever-rj45-pinout.svg)

| Pin | Signal |
|---|---|
| 1, 2 | +5 V (7.5 V on some models; limited current — ESP32 WiFi peaks can brown out, prefer a separate buck converter from the battery) |
| 3, 4 | RS-485 B (−) |
| 5, 6 | RS-485 A (+) |
| 7, 8 | GND |

If the controller doesn't respond, swap A/B first — vendor labelling is inconsistent.

ESP32-S3-Zero ↔ TTL-RS485 module wiring. The transceiver is an **auto-direction TTL-RS485 module** (JZK; TTL side: VCC, TXD, RXD, GND; RS-485 side: A+, B−, GND) — no DE/RE pin:

![ESP32-S3-Zero to TTL-RS485 module wiring](docs/esp32-rs485-wiring.svg)

| ESP32-S3-Zero | TTL-RS485 module | Epever RJ45 |
|---|---|---|
| 3V3 | VCC | |
| GPIO6 (RX) | RXD | |
| GPIO5 (TX) | TXD | |
| GND | GND (TTL side) | |
| | GND (RS-485 side) | 7, 8 |
| | B− | 3, 4 |
| | A+ | 5, 6 |

- UART1 routed through the GPIO matrix: `Serial1.begin(115200, SERIAL_8N1, 6 /*RX*/, 5 /*TX*/)`.
- Module VCC from 3V3, not 5 V: the module's output then uses 3.3 V levels (ESP32 GPIOs are not 5 V tolerant).
- This module labels TXD/RXD from the ESP32's side: TXD ← GPIO5, RXD → GPIO6 (confirmed on the soldered board 2026-12-02; the crossed wiring gave a red LED, error 0xE2). Other modules may be crossed: swap TXD/RXD, then A/B.
- The user measured no connection between the RS-485-side GND and the ESP32 ground; it works with RJ45 7/8 on that terminal.
- `PIN_RS485_DE = -1` in `src/main.cpp` disables direction control. For a MAX3485-style transceiver with DE/RE, set it to 7 and add a 10 kΩ pull-down from DE/RE to GND (keeps the bus idle while the pin floats at boot).
- Power: 24 V → 5 V buck converter (input rated for at least 32 V; temporarily fed from a 12 V supply for testing, 2026-12-02) on the 24 V house battery into the S3-Zero `5V` pad (accepts 3.7–6 V, on-board 3.3 V LDO, 800 mA). Epever +5 V pins are not connected. Many modules have a 120 Ω termination resistor on board; fine for short cables.
- S3-Zero pins to avoid: GPIO43/44 (UART0, boot log), GPIO14–16 (solder pads only, not on the edge), GPIO21 (WS2812 RGB LED), GPIO0 (BOOT button), GPIO3/45/46 (strapping), GPIO33–37 (not broken out, PSRAM).
- GPIO5/6/7 are broken out on the edge pins (confirmed on the physical board). Pinout reference: [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-Zero).

## Modbus protocol

- 115200 baud, 8N1, slave ID 1 (older LS-B units may use 9600).
- Reference: Epever "Tracer-AN/BN Modbus Protocol" PDF for the register map.
- Load on/off: coil `0x0002` (controller load must be in manual mode).
- Battery type and charge voltages: holding registers from `0x9000`. Writing wrong values can damage the battery — keep these behind a protected settings page with validation.
- Only one Modbus master may be on the bus: the ESP32 cannot share the port with the Epever USB cable or WiFi dongle.
