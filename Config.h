#pragma once

// Upload with false for the real receiving details below. Set true for a no-money rehearsal.
constexpr bool PRACTICE_MODE = true;
// Keypad entries are always masked on the physical display and in normal logs.
constexpr char WIFI_NAME[] = "LockerLab";
constexpr char WIFI_PASSWORD[] = "LockerDemo32";
constexpr char DEFAULT_RECEIVER[] = "03000790500";
constexpr char DEFAULT_TITLE[] = "Muhammad Hanzalah Saleem";

// Duration starts when the operator approves the transfer. Amounts are in PKR.
struct Plan { const char* label; unsigned minutes; unsigned price; };
constexpr Plan PLANS[] = {{"Quick access", 1, 10}, {"Short stay", 15, 50}, {"Hourly", 60, 100}};
constexpr int PLAN_COUNT = sizeof(PLANS) / sizeof(PLANS[0]);
constexpr int LOCKERS = 3;
constexpr unsigned PULSE_MS = 5000;

// Built-in Wire driver for a standard 16x2 PCF8574 backpack.
// Set to 0 to run with the panel unplugged. No LCD library to install.
#define LOCKER_USE_LCD 1

// Example header pins on Espressif ESP32-S3-DevKitC-1. Match the GPIO labels on your board.
// 4x4 matrix keypad: four row wires and four column wires (8 signal wires total).
// Example for ESP32-S3-DevKitC-1; GPIO10 is the added fourth column.
constexpr int ROW_PINS[4] = {4, 5, 6, 11};
constexpr int COLUMN_PINS[4] = {15, 16, 17, 10};
constexpr int FITTED_LOCKERS = 1;
constexpr int LATCH_PINS[LOCKERS] = {18, -1, -1};
// true = output goes HIGH to activate (typical MOSFET driver).
// Change to false only if your 5 V relay board is confirmed active-LOW.
constexpr bool LATCH_ACTIVE_HIGH = true;
// USB LED pair: GPIO21 -> 1k -> green anode, green cathode -> GND.
// ESP 3V3 -> separate 1k -> red anode, red cathode -> GPIO14 (LOW lights the red LED).
constexpr int RENTAL_RED_PIN = 14;
constexpr int STATUS_LED_PIN = 21;
// Explicit I2C pins for ESP32-S3-DevKitC-1 when the optional LCD is enabled.
constexpr int I2C_SDA_PIN = 8;
constexpr int I2C_SCL_PIN = 9;
// Minimum rest after each pulse in this prototype. Follow the chosen coil's duty rating.
constexpr unsigned COIL_REST_MS = 20000;
