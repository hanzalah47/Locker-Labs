#pragma once
#include <Arduino.h>
#include "Config.h"
#include <esp_timer.h>
#include "Display.h"

// Follow the console used for commands, on either supported USB connector.
static Print* eventLog = &Serial;
static unsigned long pulseCount = 0;

// GPIO14 sinks current through the red LED and its own 1k resistor.
static bool redRequested = false;
inline void rentalRed(bool on) {
  redRequested = on;
  digitalWrite(RENTAL_RED_PIN, on ? LOW : HIGH);
}

inline void latchOutput(int index, bool open) {
  const int pin = LATCH_PINS[index];
  if (pin >= 0) digitalWrite(pin, (open == LATCH_ACTIVE_HIGH) ? HIGH : LOW);
  if (index == 0 && open) rentalRed(false);
  if (index == 0) digitalWrite(STATUS_LED_PIN, open ? HIGH : LOW);
  eventLog->printf("OUTPUT | Locker %02d | %s | ", index + 1,
                open ? "RELEASE ACTIVE" : "OUTPUT IDLE");
  if (pin >= 0) {
    eventLog->printf("GPIO%d=%s | status LED GPIO%d=%s\n", pin,
                  digitalRead(pin) == HIGH ? "HIGH" : "LOW", STATUS_LED_PIN,
                  digitalRead(STATUS_LED_PIN) == HIGH ? "ON" : "OFF");
  } else {
    eventLog->printf("SIMULATED only | status LED GPIO%d=%s\n", STATUS_LED_PIN,
                  digitalRead(STATUS_LED_PIN) == HIGH ? "ON" : "OFF");
  }
}

// The timer task releases the coil even while a Wi-Fi request occupies the sketch loop.
static esp_timer_handle_t coilTimer = nullptr;
static void cutoffCoil(void*) {
  digitalWrite(LATCH_PINS[0], LATCH_ACTIVE_HIGH ? LOW : HIGH);
  digitalWrite(STATUS_LED_PIN, LOW);
}

inline bool startPulse(int index, uint64_t durationMs) {
  if (LATCH_PINS[index] < 0) { latchOutput(index, true); return true; }
  if (index != 0 || !coilTimer) {
    eventLog->println("OUTPUT | ERROR | physical output unavailable (timer not ready)");
    return false;
  }
  const int activeLevel = LATCH_ACTIVE_HIGH ? HIGH : LOW;
  rentalRed(false);
  digitalWrite(LATCH_PINS[0], activeLevel);
  digitalWrite(STATUS_LED_PIN, HIGH);
  if (esp_timer_start_once(coilTimer, durationMs * 1000) != ESP_OK) {
    cutoffCoil(nullptr);
    eventLog->println("OUTPUT | ERROR | release timer could not start; output forced inactive");
    return false;
  }
  ++pulseCount;
  eventLog->printf("OUTPUT | Locker 01 | PULSE START | GPIO%d=%s | duration=%llu ms\n",
                LATCH_PINS[0], activeLevel == HIGH ? "HIGH" : "LOW",
                static_cast<unsigned long long>(durationMs));
  return true;
}

inline void startHardware() {
  pinMode(RENTAL_RED_PIN, OUTPUT);
  rentalRed(false);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);
  for (int i = 0; i < LOCKERS; ++i) {
    const int pin = LATCH_PINS[i];
    if (pin >= 0) {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LATCH_ACTIVE_HIGH ? LOW : HIGH);
    }
  }
  eventLog->printf("HARDWARE | default keypad rows=%d,%d,%d,%d columns=%d,%d,%d,%d\n",
                ROW_PINS[0], ROW_PINS[1], ROW_PINS[2], ROW_PINS[3],
                COLUMN_PINS[0], COLUMN_PINS[1], COLUMN_PINS[2], COLUMN_PINS[3]);
  eventLog->printf("HARDWARE | output GPIO=%d | active level=%s | status LED GPIO=%d\n",
                LATCH_PINS[0], LATCH_ACTIVE_HIGH ? "HIGH" : "LOW", STATUS_LED_PIN);
  esp_timer_create_args_t args{};
  args.callback = cutoffCoil;
  args.name = "locker_cutoff";
  if (esp_timer_create(&args, &coilTimer) != ESP_OK)
    eventLog->println("Coil timer unavailable. Physical release disabled.");
  beginDisplay(*eventLog);
}
