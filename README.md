# Camper solar monitor

ESP32 firmware that reads an Epever solar charge controller over RS-485 Modbus and shows the live values on your phone. The ESP32 runs its own WiFi access point, so no router or internet is needed in the van: connect to the WiFi network and open `http://192.168.4.1`.

**Status:** monitoring works on the bench (access point and dashboard verified on hardware). Not yet tested with a real controller connected. Load control and charge settings are not implemented yet.

## What it shows

- Battery voltage, state of charge, charging state (boost / float / equalize) and battery status
- Solar panel power, voltage and current
- Load power, voltage and current
- Battery and controller temperature

Values update every 2 seconds over a WebSocket. The same data is available as JSON at `/api/status`.

The on-board RGB LED shows the status: **blue** = booting, **green** = controller answering, **red** = no answer from the controller.

## Hardware

- [Waveshare ESP32-S3-Zero](https://www.waveshare.com/wiki/ESP32-S3-Zero)
- MAX3485 (3.3 V RS-485 transceiver) module or chip
- 12 V → 5 V buck converter to power the ESP32 from the house battery
- RJ45 cable to the Epever COM port
- 10 kΩ resistor (DE/RE pull-down), 100 nF capacitor

Supported controllers: Epever models with an RJ45 RS-485 COM port, such as Tracer AN/BN, Triron, XTRA and LS-B.

### Epever COM port

![Epever RJ45 COM port pinout](docs/epever-rj45-pinout.svg)

### Wiring

![ESP32-S3-Zero to MAX3485 wiring](docs/esp32-max3485-wiring.svg)

| ESP32-S3-Zero | MAX3485 | Epever RJ45 |
|---|---|---|
| GPIO6 | RO | |
| GPIO7 (+ 10 kΩ to GND) | /RE + DE | |
| GPIO5 | DI | |
| 3V3 | VCC (+ 100 nF to GND) | |
| | B | pins 3, 4 |
| | A | pins 5, 6 |
| GND | GND | pins 7, 8 |
| 5V ← buck converter | | |

- Don't power the ESP32 from the Epever's +5 V pins (1, 2): they supply too little current for WiFi.
- If the LED stays red with everything connected, swap A and B first. Vendors label them inconsistently.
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
| `src/epever.cpp` | Modbus register reading |
| `src/web.cpp` | WiFi access point, web server, WebSocket |
| `src/dashboard.h` | The dashboard page |
| `include/secrets.example.h` | WiFi credentials template |
| `docs/` | Pinout and wiring diagrams |
