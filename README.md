# Camper solar monitor

ESP32 firmware that reads an Epever solar charge controller over RS-485 Modbus and shows the live values on your phone. The ESP32 runs its own WiFi access point, so no router or internet is needed in the van: connect to the WiFi network and open `http://192.168.4.1`.

**Status:** monitoring and the charge mode switch work with a real controller. Load control is not implemented yet.

## What it shows

- Battery voltage, state of charge, charging state (boost / float / equalize) and battery status
- Solar panel power, voltage and current
- Load power, voltage and current
- Battery and controller temperature
- A graph of the charging power over the last 24 hours (5-minute averages; starts empty after a restart)

Values update every 2 seconds over a WebSocket. Other devices can read the same data as JSON: see [API](#api).

The on-board RGB LED shows the status: **blue** = booting, **green** = controller answering, **red** = no answer from the controller.

## Charge modes

The **Settings** tab shows the controller's parameters and can switch between two charge modes. Switching writes these values to the controller:

| Parameter (MT50 name) | Normal | Conservation |
|---|---|---|
| Equalize (EquilV) | 27.60 V | 26.50 V |
| Boost (RaisV) | 27.60 V | 26.50 V |
| Float (FloCharg) | 26.80 V | 26.40 V |
| Boost reconnect (RaisRcv) | 26.40 V | 26.30 V |
| Boost duration (RaisDur) | 60 min | 10 min |

**These values are for one specific 24 V battery.** Wrong charge voltages can damage a battery: set your own in `src/charge_profiles.h` before using the switch. The controller's battery type must be **User**. The firmware checks the values before writing and reads them back afterwards.

## Hardware

- [Waveshare ESP32-S3-Zero](https://www.waveshare.com/wiki/ESP32-S3-Zero)
- TTL-RS485 module with automatic direction control (pins VCC, TXD, RXD, GND and A+, B−)
- 24 V → 5 V buck converter (input rated for at least 32 V) to power the ESP32 from the house battery
- RJ45 cable to the Epever COM port

Supported controllers: Epever models with an RJ45 RS-485 COM port, such as Tracer AN/BN, Triron, XTRA and LS-B.

### ESP32-S3-Zero pinout

![Waveshare ESP32-S3-Zero pinout](docs/ESP32-S3-Zero-Pinout.webp)

*Pinout image: [Waveshare](https://www.waveshare.com/wiki/ESP32-S3-Zero).* This project uses 3V3, GND, 5V, GPIO5 and GPIO6 (left edge). GPIO21 drives the on-board RGB LED.

### Epever COM port

![Epever RJ45 COM port pinout](docs/epever-rj45-pinout.svg)

### Wiring

![ESP32-S3-Zero to TTL-RS485 module wiring](docs/esp32-rs485-wiring.svg)

| ESP32-S3-Zero | TTL-RS485 module | Epever RJ45 |
|---|---|---|
| 3V3 | VCC | |
| GPIO5 (TX) | TXD | |
| GPIO6 (RX) | RXD | |
| GND | GND (next to VCC) | |
| | GND (next to A+/B−) | pins 7, 8 |
| | B− | pins 3, 4 |
| | A+ | pins 5, 6 |
| 5V ← buck converter | | |

- Power the module from the ESP32's 3V3 pin, not 5 V: the ESP32's pins can't take 5 V signals.
- Don't power the ESP32 from the Epever's +5 V pins (1, 2): they supply too little current for WiFi.
- Wiring as tested with a JZK TTL-RS485 module, which labels TXD/RXD from the ESP32's side. Vendors are inconsistent: if the LED stays red with everything connected, swap TXD and RXD, then swap A and B.
- Using a MAX3485 transceiver with a DE/RE pin instead? Connect DE/RE to GPIO7 with a 10 kΩ pull-down to GND, and set `PIN_RS485_DE = 7` in `src/main.cpp`.
- Only one device can talk to the Epever at a time. Unplug the Epever USB cable or WiFi dongle.

## Building and flashing

Requires [PlatformIO](https://platformio.org/) (CLI or the VS Code extension).

1. Set the WiFi name and password:
   ```bash
   cp include/secrets.example.h include/secrets.h
   # edit include/secrets.h — the password needs at least 8 characters
   ```
2. Build and flash over USB:
   ```bash
   pio run -t upload
   ```
3. Press the **RESET** button on the board to start the new firmware.
4. Optional, to see the serial log:
   ```bash
   pio device monitor
   ```

The S3-Zero uses the ESP32's native USB port. If the upload can't find the board or the port keeps disappearing, hold **BOOT**, press **RESET**, release **BOOT**, and upload again.

From WSL, the USB device must first be forwarded with [usbipd-win](https://github.com/dorssel/usbipd-win).

## Using it

1. Connect your phone to the WiFi network set in `include/secrets.h` (default `Camper-Solar`).
2. Open `http://192.168.4.1`.

Your phone may warn that the network has no internet. Choose to stay connected.

## API

Other devices on the ESP32's WiFi can read the data as JSON over HTTP, for example a laptop, a script or Home Assistant. The API is **read-only**; the only way to change anything is the WebSocket described below.

- Base URL: `http://192.168.4.1`. Devices must join the ESP32's own WiFi network; it is not reachable from other networks.
- No login beyond the WiFi password.
- Replies are `application/json` with `Cache-Control: no-store`.
- No CORS headers: scripts and tools work, but a web page served from another address can't fetch the data in a browser.
- Unknown URLs redirect to the dashboard instead of returning 404.

```bash
curl http://192.168.4.1/api/status
```

### `GET /api/status`

Live values, read from the controller every 2 seconds.

```json
{
  "type": "status", "valid": true, "error": 0, "ageMs": 840,
  "pv": { "v": 38.2, "a": 3.1, "w": 118.4 },
  "battery": { "v": 27.12, "a": 4.1, "w": 111.2, "soc": 87, "temp": 21.5,
               "state": "Normal", "charging": "Boost" },
  "load": { "v": 27.1, "a": 0.4, "w": 10.8 },
  "deviceTemp": 28.0
}
```

| Field | Meaning |
|---|---|
| `valid` | `true` if the last poll of the controller succeeded. When `false`, the other values are the last known ones (zeros before the first successful poll). |
| `error` | Modbus result of the last failed poll, as a decimal number: `226` (0xE2) no answer, `227` (0xE3) bad checksum, `224`/`225` (0xE0/0xE1) wrong reply, `1`–`4` error reported by the controller. `0` after a success. |
| `ageMs` | Milliseconds since the last successful poll, calculated per request; `-1` before the first one. If it keeps growing past a few seconds, no new data is arriving. |
| `pv.v` / `.a` / `.w` | Solar panel voltage (V), current (A) and power (W) |
| `battery.v` | Battery voltage (V) |
| `battery.a` / `.w` | Charging current (A) and power (W) into the battery |
| `battery.soc` | State of charge (%), as estimated by the controller |
| `battery.temp` | Battery temperature (°C) |
| `battery.state` | `Normal`, `Overvoltage`, `Undervoltage`, `Low voltage disconnect`, `Fault`, `Over temperature` or `Low temperature` |
| `battery.charging` | `Not charging`, `Float`, `Boost` or `Equalize` |
| `load.v` / `.a` / `.w` | Load output voltage (V), current (A) and power (W) |
| `deviceTemp` | Controller temperature (°C) |

### `GET /api/settings`

The controller's parameters. Read once when the controller first answers and again after a refresh from the Settings tab, not on every request: `ageMs` says how old they are.

| Field | Meaning |
|---|---|
| `valid`, `error`, `ageMs` | As in `/api/status`, for the last settings read. The fields below are only present when `valid` is `true`. |
| `batteryType` | `0` User, `1` Sealed, `2` Gel, `3` Flooded (other numbers: model-specific) |
| `capacityAh` | Battery capacity (Ah) |
| `tempCompensation` | Temperature compensation (mV/°C/2V) |
| `overVoltageDisconnect`, `chargingLimit`, `overVoltageReconnect`, `equalizeVoltage`, `boostVoltage`, `floatVoltage`, `boostReconnect`, `lowVoltageReconnect`, `underVoltageWarningReconnect`, `underVoltageWarning`, `lowVoltageDisconnect`, `dischargingLimit` | Voltage thresholds (V) |
| `loadControlMode` | `0` manual, `1` light on/off, `2` light on + timer, `3` time control |
| `ratedVoltageCode` | System voltage: `0` auto, `1` 12 V, `2` 24 V |
| `equalizeDurationMin`, `boostDurationMin` | Equalize and boost duration (minutes) |
| `batteryManagementMode` | `0` voltage compensation, `1` SOC |
| `mode` | `"normal"` or `"conservation"` when the controller's values match that charge mode, `null` otherwise |
| `profiles` | The charge modes the firmware can switch to, with their voltages and boost duration. Always present. |

`loadControlMode`, `ratedVoltageCode`, the two durations and `batteryManagementMode` are `null` if the controller doesn't support them.

### `GET /api/history`

Charging power over the last 24 hours: 288 averages of 5 minutes each, oldest first. Kept in memory, so it starts empty after a restart.

```json
{ "bucketSec": 300, "ageSec": 112, "watts": [null, null, 0, 0, 14, 96, 118] }
```

| Field | Meaning |
|---|---|
| `bucketSec` | Length of each average, in seconds (300) |
| `ageSec` | Seconds since the newest (last) average started; that one is still being filled |
| `watts` | Average charging power (W) per 5 minutes; `null` means no data |

The ESP32 has no clock, so times are relative: the last entry started `ageSec` seconds ago, and each earlier entry `bucketSec` seconds before the next.

### WebSocket `ws://192.168.4.1/ws`

The dashboard uses this for live updates. On connecting, a client receives the current status and settings; after that a `status` message after every poll and a `settings` message after every settings read, with the same content as the endpoints above.

A client can send two text commands:

| Command | Effect |
|---|---|
| `refreshSettings` | Reads the settings from the controller again; a `settings` message follows. |
| `setMode:normal` / `setMode:conservation` | **Writes the charge voltages to the controller.** A `{"type":"modeResult","ok":true,"message":"..."}` message follows, then the new settings. The firmware refuses unsafe writes, but anyone on the WiFi can send this. |

## Project layout

| Path | Contents |
|---|---|
| `src/main.cpp` | Pin settings and the poll loop |
| `src/epever.cpp` | Modbus register reading, writing charge modes |
| `src/charge_profiles.h` | Values for the Normal and Conservation charge modes |
| `src/history.cpp` | Charging power history for the graph |
| `src/web.cpp` | WiFi access point, web server, WebSocket |
| `src/dashboard.h` | The dashboard page |
| `include/secrets.example.h` | WiFi credentials template |
| `docs/` | Pinout and wiring diagrams |
