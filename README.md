# SmartLock (LockerLab): ESP32-S3 Student Locker Rental System

A QR-activated, subscription-based locker station built around an ESP32-S3.
A student connects to the station Wi-Fi, picks a locker and a rental plan on a
phone web page, and the operator approves the payment. The student then enters a
six-digit access code on a 4x4 keypad (or on the web page) to release the latch.

Final project, CE-100 ICT, BE Mechatronics (2026-2030), Department of
Mechatronics Engineering, Air University, Islamabad.
Team: Alina (2600785), Hanzalah (2600806), Muneeba (2600857).
Supervisor: Umer Farooq.

Live demo page: https://locker-labs.opalcurry8193.chatgpt.site/

## Features
- Phone web interface with three pages: Rent & unlock, Dashboard and Admin
- Rental plans: Quick access (1 min, PKR 10), Short stay (15 min, PKR 50), Hourly (60 min, PKR 100)
- Timer starts when the operator approves the transfer
- Admin page for payment approvals and receiving-account settings
- Live dashboard of locker state and latch output
- 4x4 matrix keypad with calibration, so the eight ribbon wires can be in any order
- Optional 16x2 I2C LCD (PCF8574) with a built-in driver; set `LOCKER_USE_LCD` to 0 to run without it
- Practice mode (`PRACTICE_MODE`) for a no-money rehearsal
- Keypad entries are always masked on the display and in the logs
- The web page, style sheet and Inter font are embedded in flash, so the page works with no internet

## Hardware
- ESP32-S3 dev module (board: ESP32S3 Dev Module)
- 4x4 membrane keypad
- 16x2 LCD with PCF8574 I2C backpack
- Latch output per locker, red/green status LEDs

## Project structure
| File | Purpose |
|---|---|
| `LockerLab.ino` | Main sketch: `beginStation()` and `serviceStation()` |
| `Config.h` | Wi-Fi, rental plans, locker count, pins, mode flags |
| `Hardware.h` | Latch and LED outputs, event log |
| `Display.h` | I2C LCD driver |
| `KeyMap.h` | Keypad wire calibration (saved in flash) |
| `LockerKeypad.h` | 4x4 key layout and keypad start-up |
| `Station.h` / `Station.cpp` | Station logic and web server |
| `WebPage.h`, `WebStyle.h`, `WebApp.h`, `StationFont.h` | Embedded HTML, CSS, JavaScript and font |

## Getting started
1. Install Arduino IDE 2.x with the ESP32 board package (Arduino-ESP32).
2. Open `LockerLab.ino`, select **ESP32S3 Dev Module** and the right COM port.
3. Edit `Config.h`: set `WIFI_NAME`, `WIFI_PASSWORD`, the receiving account, and pin numbers for your board.
4. Upload the sketch.
5. Connect a phone to the station Wi-Fi and open `http://192.168.4.1`.
   Admin page: `/admin/`. Dashboard: `/dashboard`.

## Security note
Change the default Wi-Fi password in `Config.h` before real use. Set
`PRACTICE_MODE` to `false` only when the real receiving details are set.

## Documentation
The full project report (design, calculations, wiring, tests) is in the `docs/` folder.