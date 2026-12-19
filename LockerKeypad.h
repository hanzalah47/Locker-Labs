#pragma once
#include <Arduino.h>
#include "Config.h"
#include "KeyMap.h"

// Physical key layout for the 4x4 keypad:
//   1  2  3  A
//   4  5  6  B
//   7  8  9  C
//   *  0  #  D
// Rows connect to ROW_PINS; columns connect to COLUMN_PINS.
static constexpr char KEYPAD_MAP[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

inline void startKeypad() {
  // Rows idle as high-impedance inputs. Columns are pulled HIGH internally.
  keymap4::normal();
  Serial.println("KEYPAD | ready | 4 rows x 4 columns | keys 0-9, *, #, A-D");
}

// Scan one row at a time by pulling it LOW; read all four pulled-up columns.
// Returns '!' when multiple keys appear pressed together, which is rejected.
inline char readMatrix() {
  char found = 0;
  for (int r = 0; r < 4; ++r) {
    digitalWrite(keymap4::rowPin(r), LOW);
    pinMode(keymap4::rowPin(r), OUTPUT);
    digitalWrite(keymap4::rowPin(r), LOW);
    delayMicroseconds(25);
    for (int c = 0; c < 4; ++c) {
      if (digitalRead(keymap4::colPin(c)) == LOW) {
        found = found ? '!' : KEYPAD_MAP[r][c];
      }
    }
    pinMode(keymap4::rowPin(r), INPUT);
    delayMicroseconds(30);
  }
  return found;
}

// Debounce and emit one event per press, requiring a release before the next.
inline char pressedKey(char sample, uint64_t now) {
  static char previous = 0;
  static uint64_t changed = 0;
  static bool ready = true;
  if (sample != previous) { previous = sample; changed = now; }
  if (now - changed < 30) return 0;
  if (!sample) { ready = true; return 0; }
  if (!ready) return 0;
  ready = false;
  return sample == '!' ? 0 : sample;
}
