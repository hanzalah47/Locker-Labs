#pragma once
#include <Arduino.h>
#include "Config.h"

#if LOCKER_USE_LCD
#include <Wire.h>

// Standard PCF8574/PCF8574A 1602 backpack. P0 RS, P1 RW (low except for the diagnostic),
// P2 enable, P3 positive backlight and P4-P7 data. Only LCD on this bus.
// Acknowledged I2C writes do not verify the LCD glass or 16 solder joints.
namespace panel {
static bool bus = false;
static uint8_t addr = 0;
static const char* result = "not started";
static bool ready = false;

inline bool sendNibble(uint8_t highBits, bool text) {
  const uint8_t bits = (highBits & 0xf0) | 0x08 | (text ? 1 : 0);
  Wire.beginTransmission(addr);
  Wire.write(bits);
  Wire.write(static_cast<uint8_t>(bits | 0x04));
  Wire.write(bits);
  if (Wire.endTransmission() != 0) {
    ready = false;
    result = "write failed. Check wiring, then send LCDTEST";
    return false;
  }
  return true;
}
inline bool sendByte(uint8_t data, bool text = false) {
  if (!sendNibble(data, text) || !sendNibble(uint8_t(data << 4), text)) return false;
  if (!text && (data == 1 || data == 2)) delay(3);
  else delayMicroseconds(60);
  return true;
}
inline bool start() {
  ready = false;
  addr = 0;
  if (!bus) bus = Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, 100000U);
  if (!bus) { result = "I2C start failed"; return false; }
  Wire.setTimeOut(25);
  // Probe only the two 7-bit expander address ranges. Avoid ambiguous writes.
  for (int i=0; i<16; ++i) {
    uint8_t candidate = (i < 8 ? 0x20 : 0x38) + (i & 7);
    Wire.beginTransmission(candidate);
    if (Wire.endTransmission() == 0) {
      if (addr != 0) { addr = 0; result = "multiple devices. Connect only the LCD"; return false; }
      addr = candidate;
    }
  }
  if (!addr) { result = "no I2C response. Check wiring, then send LCDTEST"; return false; }
  delay(60);
  // Bring the LCD back to 4-bit mode even after a warm ESP32 reset.
  for (int i=0; i<3; ++i) {
    if (!sendNibble(0x30, false)) return false;
    delay(6);
  }
  if (!sendNibble(0x20, false)) return false;
  delay(2);
  if (!sendByte(0x28) || !sendByte(0x08) || !sendByte(0x01) ||
      !sendByte(0x06) || !sendByte(0x0c)) return false;
  result = "I2C writes acknowledged. Check visible text";
  ready = true;
  return true;
}
// Test the LCD controller independently of the backpack address ACK.
// On a conventional PCF8574, writing 1 releases each data pin for reading.
// Read the AC twice at different positions. RW may be hardwired low on
// some boards. An inconclusive result never disables normal writes.
inline bool expander(uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(value);
  return Wire.endTransmission()==0;
}
inline bool readCursor(uint8_t position) {
  if(!sendByte(0x80 | position)) return false;
  delay(2);
  uint8_t ac=0;
  bool ok=expander(0xF8); // E, RW, RS low, DB4..7 released, backlight on
  for(int i=0;i<2;++i) {
    if(!expander(0xFA) || !expander(0xFE)) ok=false;
    if(ok && Wire.requestFrom(addr,static_cast<size_t>(1))==1) {
      int v=Wire.read();
      if(v<0) ok=false;
      else ac=uint8_t((ac<<4) | ((v>>4)&15));
    } else ok=false;
    if(!expander(0xFA)) ok=false;
  }
  if(!expander(0xF8)) ok=false;
  return ok && ac==position;
}
inline void checkController(Print& port) {
  if(!ready) return;
  const bool a=readCursor(0x05);
  const bool b=ready && readCursor(0x4A);
  port.println(a && b ?
    "LCD | controller replied twice. If blank, adjust the blue contrast screw and check supply." :
    "LCD | backpack found, controller readback inconclusive. Check 16 joints and voltage. Some boards lack RW.");
  // Always restore normal write mode, even if the read operation was unsupported.
  start();
}
inline bool line(uint8_t offset, const char* text) {
  if (!sendByte(0x80 | offset)) return false;
  for (int i=0; i<16; ++i) {
    uint8_t c = *text ? uint8_t(*text++) : uint8_t(' ');
    if (!sendByte(c, true)) return false;
  }
  return true;
}
inline bool screen(const char* title, const char* message) {
  return ready && line(0, title) && line(0x40, message);
}
}
#endif

inline void lcdReport(Print& port) {
#if LOCKER_USE_LCD
  port.printf("LCD | SDA=%d SCL=%d | %s", I2C_SDA_PIN, I2C_SCL_PIN, panel::result);
  if (panel::addr) port.printf(" | address 0x%02X", (unsigned)panel::addr);
  port.println("");
#else
  port.println("LCD disabled in Config.h");
#endif
}
inline void beginDisplay(Print& port) {
#if LOCKER_USE_LCD
  if (panel::start()) panel::screen("Locker Labs", "Starting...");
  lcdReport(port);
#else
  (void)port;
#endif
}
