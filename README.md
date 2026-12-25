# Factory Safety Monitoring and Control System

A Zigbee sensor node that watches temperature, humidity and gas/smoke in a factory zone, raises a local alarm on its own, and reports to a web dashboard with two-way control.

> This is the `optimized` branch. It has not been run on the hardware yet; the hardware-tested version is v1.0 on [`main`](../../tree/main).

![Dashboard](docs/dashboard.png)
*Dashboard from the `optimized` branch, running on simulated sensor data.*

## Features

- **Local alarm:** the ESP32 drives the fan, LEDs and buzzer itself, so warnings do not depend on the network.
- **Two-way link:** JSON telemetry goes up over Zigbee; dashboard commands come back down.
- **Live dashboard:** gauges, history charts, status and manual switches in Node-RED.
- **Cloud storage:** latest readings and history in Firebase Realtime Database.

## Architecture

```mermaid
flowchart LR
  S[SHT31 + MQ-2] --> E[ESP32]
  E --> O[Fan / LEDs / buzzer]
  E <-->|UART| R[CC2530 router]
  R <-->|Zigbee| C[CC2530 coordinator]
  C <-->|UART| N[Raspberry Pi: Node-RED + Mosquitto]
  N <--> D[Web dashboard]
  N --> F[(Firebase)]
```

| Part | Used for |
|---|---|
| ESP32-DevKitC-32U | Sensor reading, thresholds, local outputs |
| SHT31 / MQ-2 | Temperature and humidity / gas and smoke |
| 2 × CC2530 | Zigbee link |
| Raspberry Pi 3 | MQTT broker, Node-RED, dashboard |

## Alarm levels

| Level | Temperature | MQ-2 (ADC) | Outputs |
|---|---|---|---|
| NORMAL | < 40 °C | < 1800 | Off |
| WARNING | 40–45 °C | 1800–2500 | Matching LED; fan on for temperature |
| DANGER | > 45 °C | > 2500 | Alert LED and buzzer; fan on for temperature |

## Hardware

<img src="docs/pcb-3d.png" width="420" alt="PCB 3D view">

*KiCad 3D view of the two-layer sensor node board.*

| Device | ESP32 GPIO |
|---|---|
| SHT31 SDA / SCL | 21 / 22 |
| MQ-2 analog (3.3 V max) | 34 |
| CC2530 RXD / TXD | 17 / 16 |
| Alert / gas / temperature LED | 12 / 26 / 27 |
| Buzzer (active low) / fan relay | 13 / 23 |

## Changes from v1.0

- Muting the buzzer now lasts only for the current alarm; a new danger sounds it again.
- The dashboard takes its alarm level from the firmware, so both use the same thresholds.
- If the SHT31 fails, the last temperature alarm state is kept and a sensor fault is shown.
- Firebase history is written on warning and danger events only.
- Firmware split into small files, with fixed buffers instead of `String`; unused Node-RED nodes removed.
- Tests that run on a PC, without hardware.

## Getting started

1. **ESP32:** install the *esp32 by Espressif* 3.x board package, *Adafruit SHT31 Library* and *Adafruit BusIO*, then flash `firmware/FactorySafety/FactorySafety.ino`. Pins and thresholds are in `Config.h`. Serial monitor: 115200 baud.
2. **CC2530:** the modules need firmware that forwards UART lines transparently. It is not part of this repository.
3. **Raspberry Pi:** install Mosquitto and Node-RED with `node-red-dashboard` and `node-red-node-serialport`, then import `node-red/flows.json`.
4. **Firebase (optional):** copy `node-red/environment.example` to `~/.node-red/environment`, fill in the URL and restart Node-RED.
5. Deploy and open `http://<pi-address>:1880/ui`.

If you change the gas thresholds, edit both `Config.h` and the top of the *System state* node.

## MQTT

| Topic | Content |
|---|---|
| `esp32/sensors` | Full JSON frame, used by the dashboard |
| `esp32/temp`, `humi`, `gas`, `smoke`, `status`, `outputs` | Single values |
| `esp32/control` | Commands: `FAN_ON/OFF`, `ALERT_ON/OFF`, `BUZZER_ON/OFF/AUTO`, `LED_TEMP_ON/OFF`, `LED_GAS_ON/OFF` |

## Tests

```bash
g++ -std=c++17 -o /tmp/t tests/test_firmware.cpp && /tmp/t
node tests/test_flows.js
```

## Note

This is a student project, not a replacement for certified fire or gas detection equipment.
