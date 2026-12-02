# Camper solar monitor

ESP32 firmware that reads an Epever solar charge controller over RS-485 Modbus and shows the live values on your phone. The ESP32 runs its own WiFi access point, so no router or internet is needed in the van: connect to the WiFi network and open `http://192.168.4.1`.

**Status:** monitoring and the charge mode switch work with a real controller. Load control is not implemented yet.

## What it shows

- Battery voltage, state of charge, charging state (boost / float / equalize) and battery status
- Solar panel power, voltage and current
- Load power, voltage and current
- Battery and controller temperature
- A graph of the charging power over the last 24 hours (5-minute averages; starts empty after a restart)

Values update every 2 seconds over a WebSocket. The same data is available as JSON at `/api/status`.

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
