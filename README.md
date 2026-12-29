# Smart Desk Clock

An ESP32 desk clock prototype that combines timekeeping, alarms, a stopwatch, environmental readings, and desk activity sensing in one OLED interface.

> **Proprietary project.** This repository is provided for viewing and evaluation only. No permission is granted to use, copy, modify, distribute, manufacture, or commercially exploit the software, design, or other project materials. See [LICENSE](LICENSE).

## What it does

The firmware is written for an ESP32 Dev Module and is organized around a small OLED user interface. Based on the source currently included, features include:

- DS3231 real-time clock date and time
- Configurable alarm with EEPROM persistence, snooze, and stop
- Stopwatch with three lap readings
- DHT22 temperature and humidity readings
- A comfort score and trend analysis tuned around Chennai-oriented thresholds
- HC-SR04 distance and HC-SR501 motion sensing
- Display inactivity sleep and button wake
- Debounced buttons with short and long press handling

The attached photographs show an early breadboard prototype. Wiring and component placement may change as the design develops.

### Prototype photos

![Front view of the breadboard clock prototype](images/prototype-front.jpeg)

![Top view of the breadboard clock prototype](images/prototype-top.jpeg)

## Hardware

The source comments identify this pin map:

| Module / signal | ESP32 pin |
| --- | ---: |
| OLED SDA and DS3231 SDA | GPIO 21 |
| OLED SCL and DS3231 SCL | GPIO 22 |
| DHT22 data | GPIO 4 |
| HC-SR04 TRIG | GPIO 12 |
| HC-SR04 ECHO | GPIO 13 |
| HC-SR501 PIR output | GPIO 33 |
| Button 1 | GPIO 26 |
| Button 2 | GPIO 27 |
| Button 3 | GPIO 14 |
| Buzzer | GPIO 25 |

**Electrical note:** The ESP32 uses 3.3 V logic. The HC-SR04 ECHO signal must be reduced to 3.3 V with a suitable voltage divider before connecting it to GPIO 13. Check each module's voltage requirements and wiring before powering the circuit.

## Build and upload

1. Install the Arduino IDE and ESP32 board support.
2. Install these Arduino libraries:
   - RTClib
   - DHT sensor library
   - Adafruit GFX Library
   - Adafruit SSD1306
3. Open [firmware/esp32-desk-clock/CLOCK.ino](firmware/esp32-desk-clock/CLOCK.ino).
4. Select an ESP32 Dev Module and the correct serial port.
5. Compile and upload, then check the serial output and display.

The firmware uses the ESP32 EEPROM emulation API. Confirm the target board package and library versions in your own environment; this repository does not pin a tested toolchain.

## Repository map

- `firmware/esp32-desk-clock/CLOCK.ino` — current Arduino sketch
- `images/` — prototype photographs
- `docs/` — project and rights notes
- `LICENSE` — restrictive, all-rights-reserved terms

## Patent application status

The supplied Intellectual Property India status image identifies application **202641104052**, titled **“System for Environmental Condition Monitoring and Alert Generation,”** with applicant **Vellore Institute of Technology, Chennai**. It shows publication on **4 September 2026** and status **“Application Awaiting Examination.”**

This repository therefore describes the record as a **published patent application pending examination**, not as a granted patent. The supplied record names the institution as applicant; this README does not claim that the repository maintainer owns or controls that application. Patent ownership, inventorship, assignment, and licensing must be confirmed with the relevant rights holder. The status image itself is not redistributed here.

## Rights and licensing

All materials in this repository are proprietary and **all rights are reserved**. Public visibility on GitHub does not grant a license to use the materials. No permission is granted to use, reproduce, modify, create derivative works from, distribute, sublicense, sell, manufacture, or commercially exploit any part of this repository.

For written permission or a license, contact the rights holder. Do not assume that a patent application or patent grants rights to this source code, or that the source code grants rights under a patent. Third-party libraries and hardware remain subject to their own terms.

See [LICENSE](LICENSE) and [docs/RIGHTS.md](docs/RIGHTS.md). This repository notice is not legal advice and does not establish who owns the underlying rights.

