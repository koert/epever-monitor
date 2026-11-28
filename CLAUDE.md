# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project status

The repository is empty; no firmware, build system or tooling exists yet. Update this file with build/flash/test commands and architecture once code is added.

## Goal

ESP32 firmware that monitors and controls an Epever solar charge controller installed in a campervan, from a phone over WiFi via a web interface served by the ESP32 itself.

- No router is assumed in the van: the ESP32 must run as a WiFi **Access Point** (dashboard at `http://192.168.4.1`); joining a phone hotspot/campsite WiFi (STA) is optional, alongside AP.
- The device runs 24/7 from the house battery, so idle power consumption matters.
- Direction under consideration: custom PlatformIO/Arduino firmware (ModbusMaster + ESPAsyncWebServer + WebSocket live updates, phone-first single-page dashboard), with ESPHome as the quick alternative. Not yet decided; Epever model and ESP32 board not yet specified.

## Hardware interface

The Epever RJ45 "COM" port is **RS-485 Modbus RTU**, not UART — an RS-485 transceiver (3.3 V MAX3485/SP3485, or an auto-direction module) sits between the ESP32 UART and the controller.

RJ45 pinout (Tracer AN/BN, Triron, XTRA, LS-B):

![Epever RJ45 COM port pinout](docs/epever-rj45-pinout.svg)

| Pin | Signal |
|---|---|
| 1, 2 | +5 V (7.5 V on some models; limited current — ESP32 WiFi peaks can brown out, prefer a separate buck converter from the battery) |
| 3, 4 | RS-485 B (−) |
| 5, 6 | RS-485 A (+) |
| 7, 8 | GND |

If the controller doesn't respond, swap A/B first — vendor labelling is inconsistent.

ESP32 ↔ MAX3485 wiring (proposed; pins not final until the board is chosen):

![ESP32 to MAX3485 wiring](docs/esp32-max3485-wiring.svg)

| ESP32 | MAX3485 | Epever RJ45 |
|---|---|---|
| GPIO16 (RX2) | 1 RO | |
| GPIO4 (HIGH = TX, LOW = RX) | 2 /RE + 3 DE | |
| GPIO17 (TX2) | 4 DI | |
| 3V3 | 8 VCC (100 nF to GND) | |
| | 7 B | 3, 4 |
| | 6 A | 5, 6 |
| GND | 5 GND | 7, 8 |

ESP32 is powered from a 12 V → 5 V buck converter on the house battery; Epever +5 V pins are not connected. 120 Ω termination between A/B only for long cables. On ESP32-WROVER, GPIO16/17 are taken by PSRAM. With an auto-direction module, drop the GPIO4 line.

## Modbus protocol

- 115200 baud, 8N1, slave ID 1 (older LS-B units may use 9600).
- Reference: Epever "Tracer-AN/BN Modbus Protocol" PDF for the register map.
- Load on/off: coil `0x0002` (controller load must be in manual mode).
- Battery type and charge voltages: holding registers from `0x9000`. Writing wrong values can damage the battery — keep these behind a protected settings page with validation.
- Only one Modbus master may be on the bus: the ESP32 cannot share the port with the Epever USB cable or WiFi dongle.
