# 🏎 Robotic Car Speed Measurement

A classroom physics project that measures and compares a robotic car's speed across flat and inclined track sections using an ESP32, laser/LDR gates, and a live WiFi leaderboard dashboard accessible from any phone or tablet.

---

## How It Works

Two laser gates are placed 50 cm apart on the track. When the car breaks each beam, the ESP32 timestamps the interrupts and calculates speed using:

```
speed (cm/s) = 50 cm ÷ time between gates (seconds)
```

The ESP32 hosts a WiFi access point and serves a web dashboard where students enter their name, see live speed results, and compete on a leaderboard — no internet required.

---

## Track Layout

```
[START]             [Gate B]              [Gate D]
   |                    |←—— 50 cm ————►  |
   |                flat stop /         incline stop
  car              incline start
released
```

- **Flat speed** = 50 cm ÷ time from release to Gate B
- **Incline speed** = 50 cm ÷ time from Gate B to Gate D
- Gate B acts as both the flat stop and the incline start timer

---

## Hardware

| Component | Details |
|---|---|
| ESP32 | 38-pin dev board |
| Laser emitter × 2 | HW-493 module, powered at 5V |
| LDR receiver × 2 | MH-Sensor-Series, powered at 3.3V |
| Momentary button | For button-start version only |
| Jumper wires | M-F and M-M |
| USB power bank | 5V 1A+ to power the ESP32 |

### Wiring

**Laser modules (HW-493) — always on, no signal pin needed**
| Pin | ESP32 |
|-----|-------|
| VCC | 5V |
| GND | GND |

**LDR receiver modules (MH-Sensor-Series)**
| Pin | Gate B → ESP32 | Gate D → ESP32 |
|-----|----------------|----------------|
| VCC | 3.3V | 3.3V |
| GND | GND | GND |
| DO  | GPIO 34 | GPIO 35 |
| AO  | not used | not used |

**Button (button-start version only)**
| Pin | ESP32 |
|-----|-------|
| One leg | GPIO 26 |
| Other leg | GND |

> **LDR calibration:** with the laser aimed at the receiver, turn the trimmer until the onboard LED turns ON. It should turn OFF when the beam is blocked.

> **LDR logic:** DO goes HIGH when beam is broken — opposite of IR sensors. Code uses RISING interrupts.

---

## Project Structure

```
robotiCar-speedMeasurement/
├── src/
│   ├── main.cpp                  # Original IR sensor version (backup)
│   ├── sensor_test.cpp           # IR sensor diagnostic tool
│   ├── laser_test.cpp            # Laser/LDR gate diagnostic tool
│   ├── main_laser_button.cpp     # Laser version — button start
│   └── main_laser_3sensor.cpp   # Laser version — 3 gate auto start
├── data/
│   └── index.html                # WiFi dashboard (served by ESP32)
├── platformio.ini
└── README.md
```

---

## PlatformIO Environments

| Environment | Description | Upload command |
|---|---|---|
| `esp32dev` | Original IR sensor version | `pio run -t upload -e esp32dev` |
| `sensor_test` | IR sensor diagnostic | `pio run -t upload -e sensor_test` |
| `laser_test` | Laser/LDR diagnostic | `pio run -t upload -e laser_test` |
| `laser_button` | Laser version, button start | `pio run -t upload -e laser_button` |
| `laser_3sensor` | Laser version, auto start | `pio run -t upload -e laser_3sensor` |

> **Note:** Always use PlatformIO's own CLI, not the system one:
> ```bash
> ~/.platformio/penv/bin/platformio run --target upload --environment laser_3sensor
> ```
> Or add the alias to `~/.bashrc`: `alias pio="~/.platformio/penv/bin/platformio"`

### Upload filesystem (dashboard HTML) — run once before first upload:
```bash
pio run --target uploadfs --environment laser_3sensor
```

---

## WiFi Dashboard

1. Power on the ESP32
2. Connect to WiFi: **CarRacer** / password: **race1234**
3. Open browser → **http://192.168.4.1**
4. Enter student name → press Ready → run the car
5. Results appear automatically, tap Save to add to leaderboard

---

## Sensor History & Notes

- **IR-08H (black modules):** require 5V to work reliably. Range very short at 3.3V. Two trimmers — one for emitter brightness, one for receiver sensitivity. Not recommended.
- **Blue FC-51 style modules:** work at 3.3V, single trimmer, more reliable. Active LOW output (FALLING interrupt).
- **HW-493 laser + MH-Sensor LDR (current solution):** most reliable. Laser powered at 5V, LDR at 3.3V. Active HIGH output when beam broken (RISING interrupt). Visible beam makes alignment easy.

---

## Physics Connection

The flat vs incline speed comparison gives students real experimental data to discuss gravity, friction, potential and kinetic energy conversion — using a system they built themselves.