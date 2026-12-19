#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <cstdlib>
#include <cstring>
#include <string>
#if defined(CONFIG_IDF_TARGET_ESP32S3) && ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
#include <HWCDC.h>
#endif
#include "Station.h"
#include "Config.h"
#include "Hardware.h"
#include "LockerKeypad.h"
#include "WebPage.h"
#include "WebStyle.h"
#include "StationFont.h"
#include "WebApp.h"

namespace {
using Text = std::string;
constexpr uint32_t SCHEMA = 0x4c4c0101;
constexpr uint64_t MIN_DATE = 1704067200000ULL;  // 2024-01-01 UTC
constexpr uint64_t MAX_DATE = 4102444800000ULL;  // 2100-01-01 UTC
enum Stage : uint8_t { Free, Payment, Correction, Review, Active, Expired };

// This structure contains only fixed-width values. One NVS blob commits an entire
// change before a receipt, a PIN, or a successful admin response is returned.
struct Booking {
  uint8_t stage;
  uint32_t minutes, amount, pin;
  uint64_t until;
  char owner[33], order[16], label[28], receiver[12], title[65], reference[33];
};
struct Store {
  uint32_t schema;
  uint64_t timeFloor;
  char receiver[12], title[65];
  Booking lockers[LOCKERS];
};
struct Output {
  uint64_t pulseEnd = 0, retryAt = 0;
  unsigned failures = 0;
};

WebServer web(80);
Preferences prefs;
Store state{};
Output outputs[LOCKERS];
uint64_t coilReadyAt = 0;
bool benchPulse=false;
Text adminPassword;
bool serving = false, storageOK = false;
uint64_t epochBase = 0, tickBase = 0, lastExpiryCheck = 0;
#if LOCKER_USE_LCD
uint64_t testDisplayEnd = 0, retryScreenAt = 0;
const char* lastScreen = nullptr;
const char* lastHeadline = nullptr;
uint8_t lastStage = Free;
bool relocked = false;
#endif

uint64_t ticks() { return static_cast<uint64_t>(esp_timer_get_time()) / 1000; }
uint64_t wallTime() { return epochBase ? epochBase + ticks() - tickBase : 0; }
Text param(const char* key) { return web.arg(key).c_str(); }
Text number(uint64_t v) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(v));
  return buffer;
}
template<size_t N> void copyTo(char (&dest)[N], const Text& source) {
  snprintf(dest, N, "%s", source.c_str());
}
Text quote(const Text& value) {
  Text out = "\"";
  for (unsigned char c : value) {
    if (c == '\\' || c == '"') { out += '\\'; out += char(c); }
    else if (c < 32) { char b[7]; snprintf(b, sizeof(b), "\\u%04x", unsigned(c)); out += b; }
    else out += char(c);
  }
  return out + '"';
}
uint64_t decimal(const Text& v) {
  if (v.empty() || v.size() > 13) return 0;
  uint64_t n = 0;
  for (char c : v) {
    if (c < '0' || c > '9') return 0;
    n = n * 10 + (c - '0');
  }
  return n;
}
Text randomHex(int words) {
  Text token;
  for (int i = 0; i < words; ++i) {
    char part[9];
    snprintf(part, sizeof(part), "%08lx", static_cast<unsigned long>(esp_random()));
    token += part;
  }
  return token;
}
Text newOrder() {
  for (;;) {
    Text id = "LL-" + randomHex(2).substr(0, 10);
    bool used = false;
    for (const auto& b : state.lockers) if (id == b.order) used = true;
    if (!used) return id;
  }
}
uint32_t newPin() {
  constexpr uint32_t span = 900000, limit = UINT32_MAX - UINT32_MAX % span;
  for (;;) {
    const uint32_t draw = esp_random();
    if (draw >= limit) continue;
    const uint32_t candidate = 100000 + draw % span;
    bool used = false;
    for (const auto& b : state.lockers) if (b.stage == Active && b.pin == candidate) used = true;
    if (!used) return candidate;
  }
}
bool commit(Store& next) {
  const uint64_t now = wallTime();
  if (now > next.timeFloor) next.timeFloor = now;
  if (prefs.putBytes("bookings", &next, sizeof(next)) != sizeof(next)) return false;
  state = next;
  return true;
}
bool load() {
  if (!prefs.begin(PRACTICE_MODE ? "lockertrain1" : "lockerlive1", false)) return false;
  if (prefs.isKey("bookings")) {
    if (prefs.getBytesLength("bookings") != sizeof(state) ||
        prefs.getBytes("bookings", &state, sizeof(state)) != sizeof(state) || state.schema != SCHEMA)
      return false;
    return true;
  }
  Store next{};
  next.schema = SCHEMA;
  copyTo(next.receiver, DEFAULT_RECEIVER);
  copyTo(next.title, DEFAULT_TITLE);
  if (!PRACTICE_MODE) {
    Preferences earlier;
    if (earlier.begin("locker-demo", true)) {
      uint8_t mask = earlier.getUChar("occupied", 0);
      earlier.end();
      for (int i = 0; i < LOCKERS; ++i) if (mask & (1U << i)) {
        next.lockers[i].stage = Expired;
        copyTo(next.lockers[i].order, "Starter-" + number(i + 1));
        copyTo(next.lockers[i].label, "Earlier booking");
      }
    }
  }
  return commit(next);
}
bool isExpired(const Booking& b) {
  return b.stage == Expired || (b.stage == Active && epochBase && wallTime() >= b.until);
}
const char* phase(const Booking& b) {
  if (isExpired(b)) return "expired";
  switch (b.stage) {
    case Free: return "free";
    case Payment: return "payment";
    case Correction: return "correction";
    case Review: return "review";
    case Active: return epochBase ? "active" : "clock";
    default: return "unavailable";
  }
}
uint64_t remaining(const Booking& b) {
  const uint64_t now = wallTime();
  return b.stage == Active && now && b.until > now ? (b.until - now + 999) / 1000 : 0;
}
// Transient UI state. Never write keypad input into Preferences.
Text digits, padNote, padEcho;
uint64_t lastKey = 0, noteUntil = 0;
// The two indicators have independent outputs. Green still has the original
// hardware-timer cutoff. The red indicator follows the paid rental clock.
uint64_t ledStart = 0;
bool ledRunning = false, ledGreen = false;
void refreshRentalRed() {
  const bool shouldLight = !outputs[0].pulseEnd && remaining(state.lockers[0]) > 0;
  if (redRequested != shouldLight) rentalRed(shouldLight);
}
void stopLeds() {
  if (!ledRunning) return;
  ledRunning = false;
  if (!outputs[0].pulseEnd) digitalWrite(STATUS_LED_PIN, LOW);
  refreshRentalRed();
  eventLog->println("LEDTEST | done. Normal rental indicators restored.");
}
void serviceLeds(uint64_t now) {
  if (!ledRunning) { refreshRentalRed(); return; }
  if (now - ledStart >= 6000 || state.lockers[0].stage != Free ||
      outputs[0].pulseEnd || !digits.empty()) { stopLeds(); return; }
  if (now - ledStart >= 3000 && !ledGreen) {
    ledGreen = true;
    rentalRed(false);
    digitalWrite(STATUS_LED_PIN, HIGH);
    eventLog->println("LEDTEST | green only for 3 seconds. GPIO21 HIGH, GPIO14 HIGH.");
  }
}

#if LOCKER_USE_LCD
// Only the foreground loop writes I2C. No LCD data is written in timer callbacks.
// The stable screen is selected from the real booking, including after a reboot.
void drawStandby(uint64_t now) {
  const auto& b = state.lockers[0];
  if (b.stage != lastStage) {
    lastStage = b.stage;
    if (!outputs[0].pulseEnd) testDisplayEnd = 0;
    relocked = false;
  }
  if (testDisplayEnd && now < testDisplayEnd) return;
  testDisplayEnd = 0;
  if (!panel::ready) {
    if (now < retryScreenAt) return;
    retryScreenAt = now + 4000;
    if (!panel::start()) return;
    lastScreen = nullptr;
  }
  const char* top = "Locker 1 locked";
  const char* bottom = "Enter 6 digits";
  if (!serving || !storageOK) {
    top = "Locker Labs"; bottom = !serving ? "Wi-Fi offline" : "Storage error";
  } else if (outputs[0].pulseEnd) {
    top = benchPulse ? "LED / relay test" : "Lock opened";
    bottom = "Locker 1";
  } else if (isExpired(b)) {
    top = "Locker locked"; bottom = "Rental expired";
  } else if (b.stage == Free) {
    top = "Locker 1"; bottom = "Available";
  } else if (b.stage == Payment) bottom = "Payment pending";
  else if (b.stage == Review) bottom = "Await approval";
  else if (b.stage == Correction) bottom = "Check payment";
  else if (b.stage != Active) bottom = "Unavailable";
  else if (!epochBase) bottom = "Open Admin";
  else if (relocked) top = "Locker locked";

  if (lastScreen && lastHeadline && !strcmp(lastScreen,bottom) && !strcmp(lastHeadline,top)) return;
  if (panel::screen(top,bottom)) { lastScreen=bottom; lastHeadline=top; }
  else { lastScreen=nullptr; retryScreenAt=now+4000; lcdReport(*eventLog); }
}
#endif
void padDisplay(const char* top, const Text& bottom, const Text& note,
                uint64_t duration, const Text& typed = Text()) {
  padNote = note;
  padEcho = typed;
  noteUntil = ticks() + duration;
#if LOCKER_USE_LCD
  lastScreen = nullptr;
  lastStage = state.lockers[0].stage;
  testDisplayEnd = noteUntil;
  if (panel::ready && !panel::screen(top, bottom.c_str())) lcdReport(*eventLog);
#else
  (void)top; (void)bottom;
#endif
}
void clearPad() {
  digits.clear(); padEcho.clear(); padNote.clear(); noteUntil = 0;
}
void serviceOutputs() {
  const uint64_t now = ticks();
  for (int i = 0; i < LOCKERS; ++i) {
    auto& out = outputs[i];
    if (out.pulseEnd && (now >= out.pulseEnd || ((i==0 && benchPulse) ? state.lockers[i].stage!=Free : !remaining(state.lockers[i])))) {
      out.pulseEnd = 0;
      latchOutput(i, false);
      if (i == 0) {
        refreshRentalRed();
        if(benchPulse) {benchPulse=false; eventLog->println("CLICK | finished. Check that the relay is OFF.");}
        eventLog->println("Locker 01 | release ended | output idle");
#if LOCKER_USE_LCD
        relocked = remaining(state.lockers[0]) > 0;
#endif
        padDisplay("Locker locked", remaining(state.lockers[0]) ? "Enter 6 digits" :
                   (isExpired(state.lockers[0]) ? "Rental expired" : "Locker 1"),
                   "Release ended. Output idle.", 2000);
      }
    }
  }
  serviceLeds(now);
  if (noteUntil && now >= noteUntil) {
    padEcho.clear(); padNote.clear(); noteUntil = 0;
  }
#if LOCKER_USE_LCD
  drawStandby(now);
#endif
}
void recordExpiry() {
  if (!storageOK || !epochBase || ticks() - lastExpiryCheck < 1000) return;
  lastExpiryCheck = ticks();
  Store next = state;
  bool changed = false;
  for (auto& b : next.lockers) if (b.stage == Active && isExpired(b)) {
    b.stage = Expired;
    b.pin = 0;
    changed = true;
  }
  if (changed) commit(next);  // The deadline still denies access if a write must be retried.
}
void privateHeaders() {
  web.sendHeader("Cache-Control", "no-store");
  web.sendHeader("Referrer-Policy", "same-origin");
  web.sendHeader("X-Content-Type-Options", "nosniff");
}
void json(int code, const Text& data) {
  privateHeaders();
  web.send(code, "application/json; charset=utf-8", data.c_str());
}
void error(int code, const Text& detail) { json(code, "{\"error\":" + quote(detail) + "}"); }
void ok() { json(200, "{\"ok\":true}"); }
void writeError() { error(503, "The station could not save this change. Keep the booking reference and retry."); }
bool ready() {
  if (storageOK) return true;
  error(503, "Booking storage is unavailable. Ask the operator before sending money.");
  return false;
}
bool admin() {
  if (web.authenticate("admin", adminPassword.c_str())) return true;
  web.requestAuthentication(DIGEST_AUTH, "LockerLab operator", "Use admin and the password shown in the USB Serial Monitor.");
  return false;
}
bool validWrite() {
  Text host = web.hostHeader().c_str();
  Text origin = web.header("Origin").c_str();
  if ((host != "192.168.4.1" && host != "192.168.4.1:80") ||
      (!origin.empty() && origin != "http://192.168.4.1" && origin != "http://192.168.4.1:80") ||
      web.header("X-Locker-Action") != "station") {
    error(403, "Open the station page on LockerLab Wi-Fi and try again.");
    return false;
  }
  return ready();
}
Text browserToken(bool create) {
  const Text cookie = web.header("Cookie").c_str();
  const Text name = PRACTICE_MODE ? "LLPractice=" : "LLRenter=";
  size_t start = 0;
  while (start < cookie.size()) {
    while (start < cookie.size() && (cookie[start] == ' ' || cookie[start] == ';')) ++start;
    size_t end = cookie.find(';', start);
    if (end == Text::npos) end = cookie.size();
    const Text pair = cookie.substr(start, end - start);
    if (pair.compare(0, name.size(), name) == 0) {
      const Text value = pair.substr(name.size());
      if (value.size() == 32 && value.find_first_not_of("0123456789abcdef") == Text::npos) return value;
    }
    start = end + 1;
  }
  if (!create) return {};
  const Text token = randomHex(4);
  const Text header = name + token + "; Path=/; Max-Age=2592000; HttpOnly; SameSite=Strict";
  web.sendHeader("Set-Cookie", header.c_str());
  return token;
}
int ownerLocker(const Text& token) {
  if (token.empty()) return -1;
  for (int i = 0; i < LOCKERS; ++i)
    if (state.lockers[i].stage != Free && token == state.lockers[i].owner) return i;
  return -1;
}
int indexParam(const char* name, int count) {
  const auto n = decimal(param(name));
  return n >= 1 && n <= static_cast<unsigned>(count) ? static_cast<int>(n) - 1 : -1;
}
Text bookingJson(int i, bool renter) {
  const auto& b = state.lockers[i];
  Text s = "{\"id\":" + number(i + 1) + ",\"order\":" + quote(b.order) + ",\"state\":" + quote(phase(b)) +
           ",\"plan\":" + quote(b.label) + ",\"minutes\":" + number(b.minutes) + ",\"amount\":" + number(b.amount) +
           ",\"seconds\":" + number(remaining(b)) + ",\"reference\":" + quote(b.reference);
  if (!PRACTICE_MODE) s += ",\"receiver\":" + quote(b.receiver) + ",\"title\":" + quote(b.title);
  if (renter && remaining(b)) s += ",\"code\":" + quote(number(b.pin));
  if (renter && i == 0 && remaining(b)) {
    const bool fresh = ticks() < noteUntil;
    s += ",\"padNote\":" + quote(fresh ? padNote : Text()) +
         ",\"padEcho\":" + quote(fresh ? padEcho : Text());
  }
  return s + "}";
}
void publicStatus() {
  if (!ready()) return;
  serviceOutputs();
  Text s = "{\"practice\":" + Text(PRACTICE_MODE ? "true" : "false") + ",\"plans\":[";
  for (int i = 0; i < PLAN_COUNT; ++i) {
    if (i) s += ',';
    s += "{\"id\":" + number(i + 1) + ",\"label\":" + quote(PLANS[i].label) +
         ",\"minutes\":" + number(PLANS[i].minutes) + ",\"amount\":" + number(PLANS[i].price) + "}";
  }
  s += "],\"lockers\":[";
  for (int i = 0; i < LOCKERS; ++i) {
    // Keep earlier bookings visible until the operator clears them.
    if (i >= FITTED_LOCKERS && state.lockers[i].stage == Free) continue;
    if (i) s += ',';
    s += "{\"id\":" + number(i + 1) + ",\"state\":" + quote(phase(state.lockers[i])) +
         ",\"seconds\":" + number(remaining(state.lockers[i])) + ",\"open\":" + (outputs[i].pulseEnd ? "true" : "false") +
         ",\"simulated\":" + (LATCH_PINS[i] < 0 ? "true" : "false") + "}";
  }
  json(200, s + "]}");
}
void myBooking() {
  if (!ready()) return;
  const int i = ownerLocker(browserToken(true));
  json(200, "{\"booking\":" + (i < 0 ? Text("null") : bookingJson(i, true)) + "}");
}
void adminData() {
  if (!admin() || !ready()) return;
  Text s = "{\"clock\":" + Text(epochBase ? "true" : "false") + ",\"receiver\":" + quote(state.receiver) +
           ",\"title\":" + quote(state.title) + ",\"bookings\":[";
  bool first = true;
  for (int i = 0; i < LOCKERS; ++i) if (state.lockers[i].stage != Free) {
    if (!first) s += ',';
    first = false;
    s += bookingJson(i, false);
  }
  json(200, s + "]}");
}
void syncClock() {
  if (!admin() || !validWrite()) return;
  if (epochBase) return ok();
  const uint64_t stamp = decimal(param("utc"));
  if (stamp < MIN_DATE || stamp >= MAX_DATE || stamp + 2000 < state.timeFloor)
    return error(422, "Check the date and time on the operator device, then refresh Admin.");
  epochBase = stamp > state.timeFloor ? stamp : state.timeFloor;
  tickBase = ticks();
  Store next = state;
  if (!commit(next)) { epochBase = 0; return writeError(); }
  ok();
}
void reserve() {
  if (!validWrite()) return;
  Text owner = browserToken(false);
  if (owner.empty()) return error(409, "Enable local cookies and reopen the renter page.");
  int i = indexParam("locker", FITTED_LOCKERS), p = indexParam("plan", PLAN_COUNT);
  if (i < 0 || p < 0) return error(400, "Choose a listed locker and plan.");
  int existing = ownerLocker(owner);
  if (existing >= 0) {
    if (existing == i) return ok();  // Retried response after the original commit.
    return error(409, "This browser already has a booking. Open your current booking.");
  }
  if (state.lockers[i].stage != Free) return error(409, "This locker has just been reserved. Select another locker.");
  Store next = state;
  Booking& b = next.lockers[i];
  b = Booking{};
  b.stage = Payment;
  copyTo(b.owner, owner); copyTo(b.order, newOrder());
  copyTo(b.label, PLANS[p].label); b.minutes = PLANS[p].minutes; b.amount = PLANS[p].price;
  copyTo(b.receiver, state.receiver); copyTo(b.title, state.title);
  if (!commit(next)) return writeError();
  ok();
}
Text referenceOf(const Text& raw) {
  if (raw.size() > 48) return {};
  Text clean;
  for (char c : raw) {
    if (c == ' ' || c == '-') continue;
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) return {};
    clean += c;
  }
  return clean.size() >= 6 && clean.size() <= 32 ? clean : Text();
}
// NVS keys have a 15-character limit. The hash is an index only. The complete
// normalized reference is kept as the value. Collisions are always blocked.
Text archiveKey(const Text& reference) {
  uint64_t hash = 14695981039346656037ULL;
  for (unsigned char c : reference) { hash ^= c; hash *= 1099511628211ULL; }
  char key[16];
  snprintf(key, sizeof(key), "r%014llx", (unsigned long long)(hash & 0x00ffffffffffffffULL));
  return key;
}
bool alreadyUsed(int own, const Text& ref) {
  if (prefs.isKey(archiveKey(ref).c_str())) return true;
  for (int i = 0; i < LOCKERS; ++i)
    if (i != own && state.lockers[i].stage != Free && ref == state.lockers[i].reference) return true;
  return false;
}
int privateOrder() {
  int i = ownerLocker(browserToken(false));
  if (i < 0 || param("order") != state.lockers[i].order) {
    error(409, "Reopen this booking in the same browser. Give the booking ID to the operator if needed.");
    return -1;
  }
  return i;
}
void submitReference() {
  if (!validWrite()) return;
  const int i = privateOrder();
  if (i < 0) return;
  const auto& b = state.lockers[i];
  const Text ref = referenceOf(param("reference"));
  if (ref.empty()) return error(400, "Enter the 6 to 32 letters or digits of the transfer ID.");
  if (b.stage != Payment && b.stage != Correction) {
    if (ref == b.reference) return ok();
    return error(409, "This booking is already under review or approved.");
  }
  if (alreadyUsed(i, ref)) return error(409, "This transfer ID is already recorded. Check the ID with the operator.");
  Store next = state;
  copyTo(next.lockers[i].reference, ref);
  next.lockers[i].stage = Review;
  if (!commit(next)) return writeError();
  ok();
}
void dropUnpaid() {
  if (!validWrite()) return;
  const int i = privateOrder();
  if (i < 0) return;
  if (state.lockers[i].stage != Payment && state.lockers[i].stage != Correction)
    return error(409, "A submitted transfer must be resolved by the operator.");
  Store next = state; next.lockers[i] = Booking{};
  if (!commit(next)) return writeError();
  ok();
}
bool archivePaid(const char* reference) {
  if (!reference[0]) return true;  // Imported, expired starter reservation.
  Text key = archiveKey(reference);
  if (prefs.isKey(key.c_str())) return prefs.getString(key.c_str(), "") == reference;
  return prefs.putString(key.c_str(), reference) == strlen(reference);
}
void decision() {
  if (!admin() || !validWrite()) return;
  const int i = indexParam("locker", LOCKERS);
  if (i < 0 || !state.lockers[i].order[0] || param("order") != state.lockers[i].order)
    return error(409, "This booking has changed. Refresh Admin.");
  const auto& b = state.lockers[i];
  const Text action = param("decision"), ref = param("reference");
  Store next = state;
  auto& edited = next.lockers[i];
  if (action == "approve" || action == "return") {
    if (action == "approve" && (b.stage == Active || b.stage == Expired) && !ref.empty() && ref == b.reference)
      return ok();
    if (b.stage != Review || ref.empty() || ref != b.reference) return error(409, "Refresh and review the current transfer ID.");
    if (action == "approve") {
      if (!epochBase) return error(409, "Refresh Admin to set the station clock before approval.");
      if (alreadyUsed(i, ref)) return error(409, "This transfer ID is already recorded for another booking.");
      edited.stage = Active; edited.pin = newPin();
      edited.until = wallTime() + static_cast<uint64_t>(edited.minutes) * 60000;
    } else { edited.stage = Correction; edited.reference[0] = '\0'; }
  } else if (action == "clear" && isExpired(b)) {
    // Archive first. A reset between writes leaves the locker occupied and safe to retry.
    if (!archivePaid(b.reference)) return writeError();
    edited = Booking{};
  } else if (action == "cancel" && (b.stage == Payment || b.stage == Correction)) {
    edited = Booking{};
  } else return error(409, "This action is unavailable for the current booking.");
  if (!commit(next)) return writeError();
  if (i == 0 && (action == "approve" || action == "clear" || action == "cancel")) clearPad();
  if (action == "clear" || action == "cancel") {
    if (outputs[i].pulseEnd) latchOutput(i, false);
    outputs[i] = Output{};
    serviceOutputs();
  }
  if (action == "approve") {
    eventLog->printf("Locker %02d | payment approved, rental started.\n", i + 1);
    serviceOutputs();
  }
  ok();
}
void changeWallet() {
  if (!admin() || !validWrite()) return;
  const Text phone = param("receiver"), title = param("title");
  if (phone.size() != 11 || phone.substr(0, 2) != "03" || phone.find_first_not_of("0123456789") != Text::npos ||
      title.empty() || title.size() > 64 || title.find_first_not_of(" ") == Text::npos)
    return error(400, "Enter an eleven-digit 03 mobile number and an account title (up to 64 bytes).");
  for (unsigned char c : title) if (c < 32 || c == 127) return error(400, "Use a single-line account title.");
  Store next = state;
  copyTo(next.receiver, phone); copyTo(next.title, title);
  if (!commit(next)) return writeError();
  ok();
}
struct AccessResult {
  int status;
  Text message;
  unsigned seconds;
  AccessResult(int code, Text detail, unsigned pulseSeconds = 0)
    : status(code), message(detail), seconds(pulseSeconds) {}
};

AccessResult checkAccess(int i, const Text& pin) {
  serviceOutputs();
  if (!storageOK) return AccessResult(503, "Station storage unavailable.");
  const auto& b = state.lockers[i]; auto& out = outputs[i];
  if (!epochBase && b.stage == Active) return AccessResult(409, "The operator must reopen Admin after this restart.");
  if (isExpired(b)) return AccessResult(403, "Rental expired. Start a new booking.");
  if (b.stage == Free) return AccessResult(403, "No booking. Reserve Locker 01 first.");
  if (b.stage != Active) return AccessResult(403, "Waiting for payment approval.");
  if (!remaining(b)) return AccessResult(403, "Rental time unavailable.");
  const uint64_t t = ticks();
  if (out.retryAt > t) return AccessResult(429, "Please wait " + number((out.retryAt - t + 999) / 1000) + " seconds and try again.");
  if (pin.size() != 6 || decimal(pin) != b.pin) {
    if (++out.failures >= 5) {
      out.failures = 0; out.retryAt = t + 30000;
      return AccessResult(429, "Five incorrect entries. Try this locker again in 30 seconds.");
    }
    return AccessResult(403, "Incorrect PIN. Check the six digits on the renter page.");
  }
  out.failures = 0;
  const uint64_t now = wallTime();
  if (now >= b.until) return AccessResult(403, "This rental has expired.");
  if (!out.pulseEnd) {
    const uint64_t left = b.until - now;
    const uint64_t duration = left < PULSE_MS ? left : PULSE_MS;
    if (LATCH_PINS[i] >= 0 && t < coilReadyAt)
      return AccessResult(429, "Latch cooling. Try again in " + number((coilReadyAt - t + 999) / 1000) + " seconds.");
    if (!startPulse(i, duration)) return AccessResult(503, "Latch driver timer unavailable.");
    out.pulseEnd = t + duration;
    if (LATCH_PINS[i] >= 0) coilReadyAt = out.pulseEnd + COIL_REST_MS;
  }
  return AccessResult(200, "", (out.pulseEnd - t + 999) / 1000);
}
void signalNotice(const Text& typed) {
  digits.clear();
  const uint64_t t = ticks();
  if (outputs[0].pulseEnd <= t) return;
  padDisplay("Lock opened",
             typed.empty() ? Text("Locker 01") : "PIN " + typed,
             PRACTICE_MODE ? "Unlocked in practice. GPIO18 active." : "Unlock signal active.",
             outputs[0].pulseEnd - t, typed);
}
void unlock() {
  eventLog->println("WEB | /api/unlock route reached");
  if (!validWrite()) {
    eventLog->println("WEB | unlock request rejected by request/security validation");
    return;
  }
  const Text codeText = param("code");
  eventLog->printf("WEB | unlock request received | code length=%u | PIN hidden\n", static_cast<unsigned>(codeText.size()));
  const int i = indexParam("locker", LOCKERS);
  if (i < 0) {
    eventLog->println("WEB | unlock denied | invalid locker number");
    return error(400, "Select the locker number on your receipt.");
  }
  const auto result = checkAccess(i, codeText);
  if (result.status != 200) {
    eventLog->printf("WEB | ACCESS DENIED | Locker %02d | status=%d | %s\n",
                  i + 1, result.status, result.message.c_str());
    return error(result.status, result.message);
  }
  if (i == 0) signalNotice(Text());
  eventLog->printf("WEB | ACCESS GRANTED | Locker %02d | release time=%u second(s)\n",
                i + 1, result.seconds);
  json(200, "{\"ok\":true,\"id\":" + number(i + 1) + ",\"seconds\":" + number(result.seconds) +
       ",\"simulated\":" + (LATCH_PINS[i] < 0 ? "true}" : "false}"));
}

// Practice-only keypad calibration stops if the booking changes.
uint8_t learnStage = Free;
Text learnOrder;
struct KeyTest {
  Print* port = nullptr;
  uint64_t last = 0;
  unsigned step = 0;
};
KeyTest keyTest;
constexpr char testOrder[] = "123A456B789C*0#D";

void endKeyTest(const char* message) {
  if (keyTest.port) keyTest.port->println(message);
  keyTest = KeyTest{};
  digits.clear();
}
void promptKey() {
  keyTest.port->printf("KEYTEST | %u/16 | press and release [ %c ]\n",
                       keyTest.step + 1, testOrder[keyTest.step]);
}
bool canLearn() {
  return PRACTICE_MODE && serving && storageOK && !outputs[0].pulseEnd;
}
void startLearn(Print& port,bool restore,bool raw=false,bool full=false,bool fix=false) {
  if (!canLearn() || keyTest.port) {
    if(keyTest.port) port.println("Send STOP to end KEYTEST first.");
    else if(!PRACTICE_MODE) port.println("MAPKEYS is available in practice mode only.");
    else if(outputs[0].pulseEnd) port.println("Wait until the release output is idle.");
    else port.println("Check STATUS for Wi-Fi or booking storage errors.");
    return;
  }
  digits.clear();
  if (restore) {
    if(keymap4::w.port) keymap4::finish("Keypad test cancelled.");
    port.println(keymap4::save(prefs,keymap4::standard) ? "Default keypad map restored." : "Could not save defaults.");
    return;
  }
  learnStage = state.lockers[0].stage;
  learnOrder = state.lockers[0].order;
  keymap4::begin(port,ticks(),raw,full,fix);
}
void beginKeyTest(Print& port) {
  if(keymap4::w.port) {port.println("MAPKEYS is running. Send STOP first.");return;}
  if (!serving || !storageOK || state.lockers[0].stage != Free || outputs[0].pulseEnd) {
    port.println("KEYTEST unavailable. The station must be ready and locker 01 free.");
    return;
  }
  digits.clear();
  keyTest = KeyTest{&port, ticks(), 0};
  port.println("KEYTEST | test keys only. STOP exits. Idle timeout 30 seconds.");
  promptKey();
}
// USB/service console only. No HTTP test route, no live or occupied locker.
void benchClick(Print& port) {
  serviceOutputs();
  if (!PRACTICE_MODE || !serving || !storageOK || state.lockers[0].stage!=Free) {
    port.println("CLICK | practice only. Locker 01 must be free. For an active booking use the valid PIN on the website.");
    return;
  }
  if (keymap4::w.port || keyTest.port || !digits.empty()) {
    port.println("CLICK | send STOP before testing.");return;
  }
  uint64_t now=ticks();
  if(outputs[0].pulseEnd || now<coilReadyAt) {
    port.println("CLICK | wait for output rest. Send STATUS for seconds remaining.");return;
  }
  port.println("CLICK | practice bench pulse, 1 second. Use empty screw terminals.");
  if(!startPulse(0,1000)) return;
  benchPulse=true;
  outputs[0].pulseEnd=now+1000;
  coilReadyAt=outputs[0].pulseEnd+COIL_REST_MS;
  padDisplay("Relay test","GPIO18 pulse","Relay test",1000);
}
void handleKey(char key, uint64_t now) {
  if(PRACTICE_MODE && keymap4::layout.spare) {
    if(key=='B') key='0';
    if(key=='C') key='*';
  }
  if (!digits.empty() && now - lastKey >= 15000) {
    digits.clear();
    eventLog->println("KEYPAD | incomplete entry cleared after 15 seconds");
    padDisplay("Entry timed out", "Try 6 digits", "Incomplete entry cleared. Try again.", 3000);
  }
  if (!key) return;
  if (outputs[0].pulseEnd) {
    if (key != '#') eventLog->println("KEYPAD | release already active");
    return;
  }
  if (key == '*') {
    digits.clear();
    eventLog->println("KEYPAD | entry cleared");
    padDisplay("Entry cleared", "Enter 6 digits", "Entry cleared.", 2200);
    return;
  }
  if (key == '#') {
    // A trailing # must never count as another attempt.
    if (digits.empty()) eventLog->println("KEYPAD | automatic check on digit 6. No # needed.");
    else eventLog->printf("KEYPAD | incomplete | %u/6. Enter the remaining digits.\n", (unsigned)digits.size());
    return;
  }
  if (key < '0' || key > '9') {
    eventLog->printf("KEYPAD | %c ignored. Use digits 0-9. Send MAPKEYS if this was a number.\n",key);
    return;
  }
  lastKey = now;
  digits += key;
  const Text typed(digits.size(), '*');
  eventLog->printf("KEYPAD | %u/6 | %s\n", (unsigned)digits.size(), typed.c_str());
  if (digits.size() < 6) {
    padDisplay("Locker 1 locked", "PIN " + typed + Text(6-typed.size(), '_'),
               "Entering PIN", 15000, typed);
    return;
  }
  // The keypad and the web form use the same checks and release timer.
  const auto result = checkAccess(0, digits);
  digits.clear();
  if (result.status == 200) {
    eventLog->printf("KEYPAD | ACCESS GRANTED | Locker 01 | %s | %u second(s)\n",
                    PRACTICE_MODE ? "UNLOCKED (demo)" : "unlock signal active", result.seconds);
    signalNotice(typed);
    return;
  }
  eventLog->printf("KEYPAD | ACCESS DENIED | %s\n",result.message.c_str());
  const auto& booking = state.lockers[0];
  const char* reason = "Incorrect PIN";
  if (result.status == 503) reason = "Station error";
  else if (result.status == 409) reason = "Open Admin";
  else if (result.status == 429) reason = outputs[0].retryAt > ticks() ? "Too many tries" : "Cooling down";
  else if (isExpired(booking)) reason = "Rental expired";
  else if (booking.stage == Free) reason = "No booking";
  else if (booking.stage != Active) reason = "Not approved";
  padDisplay(reason, "PIN " + typed, result.message, 5000, typed);
}

void serviceKeypad(uint64_t now) {
  if (keymap4::w.port) {
    if (!canLearn() || state.lockers[0].stage != learnStage || learnOrder != state.lockers[0].order)
      keymap4::finish("Keypad test cancelled because the booking changed.");
    else {
      const bool full = keymap4::w.full;
      const int oldStep = keymap4::w.step;
      keymap4::poll(prefs,now);
#if LOCKER_USE_LCD
      if (full && keymap4::w.port && oldStep!=keymap4::w.step) {
        char text[17];
        snprintf(text,sizeof(text),"Next key  [ %c ]",keymap4::expected());
        padDisplay("Keypad test",text,"Calibrating keypad",60000);
      } else if (full && !keymap4::w.port) {
        // The serial console carries the authoritative test result.
        if(keymap4::fullPassed && keymap4::layout.spare) padDisplay("FIX PASS 12/12","B = 0  C = clear","Top rows saved",5000);
        else if(keymap4::fullPassed) padDisplay("PASS 16/16","Keypad saved","Keypad saved",5000);
        else padDisplay("Test ended","See Serial","See Serial Monitor",3500);
      }
#endif
    }
    // Require a released keypad before normal PIN input after any test.
    pressedKey('!',now);
    return;
  }
  const char key = pressedKey(readMatrix(), now);
  if (keyTest.port && keyTest.step==99) {
    if(!canLearn() || now-keyTest.last>=60000) {
      endKeyTest("KEYS finished. Normal PIN input restored."); return;
    }
    if(key) {
      keyTest.last=now;
      keyTest.port->printf("KEYS | [ %c ]%s | test only, STOP exits\n",key,
        keymap4::layout.spare && key=='B'?" also enters 0":keymap4::layout.spare && key=='C'?" also clears":"");
      char message[17]; snprintf(message,sizeof(message),"Read [ %c ]",key);
      padDisplay("Keypad test",message,"Key test",2500);
    }
    return;
  }
  if (keyTest.port) {
    if (state.lockers[0].stage != Free || !storageOK || now - keyTest.last >= 30000) {
      endKeyTest("KEYTEST ended. Timeout or booking change.");
      return;
    }
    if (!key) return;
    keyTest.last = now;
    if (key != testOrder[keyTest.step]) {
      keyTest.port->printf("KEYTEST | detected [ %c ] instead. Check rows and columns.\n", key);
    } else if (++keyTest.step == 16) {
      endKeyTest("PASS 16/16 | keypad test complete. Normal entry restored.");
      return;
    }
    promptKey();
    return;
  }
  handleKey(key, now);
}

void page() {
  privateHeaders();
  web.sendHeader("Content-Security-Policy",
    "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
    "img-src 'self' data:; font-src data:; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
  web.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
}
// The UART bridge and native USB need separate buffers. A reply goes back
// to the same port that received its command.
struct ConsoleLine {
  Text text;
  uint64_t lastByte = 0;
  bool tooLong = false;
};
ConsoleLine uartLine;
#if ARDUINO_USB_CDC_ON_BOOT
// The core owns the Hardware CDC or TinyUSB CDC device selected in Tools.
#define LOCKER_USB_PORT Serial
#elif defined(CONFIG_IDF_TARGET_ESP32S3) && ARDUINO_USB_MODE
// Hardware CDC and JTAG can also receive commands with CDC On Boot disabled.
HWCDC nativeMonitor;
#define LOCKER_USB_PORT nativeMonitor
#endif
#ifdef LOCKER_USB_PORT
ConsoleLine usbLine;
#endif

void info(Print& port) {
  port.println(PRACTICE_MODE ? "PRACTICE | No real payment. GPIO18 still pulses." : "LIVE | Manual receipt verification required.");
  port.printf("\nLockerLab Wi-Fi: %s   Wi-Fi key: %s\nStation: http://192.168.4.1/\n", WIFI_NAME, WIFI_PASSWORD);
  if (!serving) {
    port.println("Wi-Fi is offline. Release BOOT and tap EN/RESET to retry. The serial console is ready.");
    return;
  }
  port.printf("Admin user: admin    Admin password: %s\n", adminPassword.c_str());
  port.println(storageOK ? "Open Admin once per restart to synchronise rental time." :
                           "Booking storage is unavailable. Check storage before taking payment.");
}

void lcdTest(Print& port,bool combined=false) {
#if LOCKER_USE_LCD
  if (outputs[0].pulseEnd || !digits.empty()) {
    port.println("LCD | wait for the pulse to finish or clear partial entry with *.");
    return;
  }
  lastScreen = nullptr;
  lastStage = state.lockers[0].stage;
  retryScreenAt = ticks()+4000;
  testDisplayEnd = 0;
  if (panel::start()) panel::checkController(port);
  if (panel::screen("LockerLab TEST", "1234567890 ABCD")) {
    testDisplayEnd = ticks() + (combined ? 60000 : 30000);
    port.println(combined ? "LCDTEST | Look for LockerLab TEST and 1234567890 ABCD before pressing 1." :
                            "LCDTEST | Expect LockerLab TEST and 1234567890 ABCD for 30 seconds.");
  }
#else
  (void)port;
#endif
  lcdReport(port);
}
void printHardwareStatus(Print& port) {
  serviceOutputs();
  port.println("\n--- LockerLab hardware status ---");
  port.printf("Mode %s | clock %s | locker 01 %s\n", PRACTICE_MODE ? "PRACTICE" : "LIVE",
              epochBase ? "set" : "open Admin to sync", phase(state.lockers[0]));
  lcdReport(port);
  const uint64_t current = ticks();
  const unsigned wait = coilReadyAt > current ? (unsigned)((coilReadyAt-current+999)/1000) : 0;
  port.printf("Timer %s | pulses since boot %lu | next pulse in %u s\n",
              coilTimer ? "ready" : "unavailable", pulseCount, wait);
  keymap4::describe(port);
  port.printf("Auto-check on digit 6 | keypad echo %s | pending %u/6\n",
              "masked", (unsigned)digits.size());
  if (keymap4::w.port) port.println(keymap4::w.raw ? "RAW active. STOP exits." : "MAPKEYS active. STOP exits.");
  port.printf("Key test %s | LCD %s | relay active %s\n", keyTest.port ? "running" : "off",
              LOCKER_USE_LCD ? "enabled" : "disabled", LATCH_ACTIVE_HIGH ? "HIGH" : "LOW");
  for (int i = 0; i < FITTED_LOCKERS; ++i) {
    const int pin = LATCH_PINS[i];
    if (pin >= 0) {
      port.printf("Locker %02d: GPIO%d=%s | pulse=%s\n", i + 1, pin,
                  digitalRead(pin) == HIGH ? "HIGH" : "LOW",
                  outputs[i].pulseEnd ? "ACTIVE" : "inactive");
    } else {
      port.printf("Locker %02d: simulated only (no output pin)\n", i + 1);
    }
  }
  port.printf("Green LED: GPIO%d=%s\n", STATUS_LED_PIN,
              digitalRead(STATUS_LED_PIN) == HIGH ? "ON" : "OFF");
  port.printf("Red LED: GPIO%d=%s (LOW lights red)\n", RENTAL_RED_PIN,
              digitalRead(RENTAL_RED_PIN) == LOW ? "ON" : "OFF");
  port.printf("Wi-Fi server: %s | booking storage: %s\n",
              serving ? "running" : "offline", storageOK ? "ready" : "unavailable");
  port.println("Note: GPIO status confirms the ESP32 output level, not the relay contact or lock movement.");
}

void finishCommand(Print& port, ConsoleLine& input) {
  if (input.tooLong) {
    port.println("Command too long. Send HELP.");
  } else {
    const size_t first = input.text.find_first_not_of(' ');
    if (first != Text::npos) {
      const Text word = input.text.substr(first, input.text.find_last_not_of(' ') - first + 1);
      eventLog = &port;
      if (word == "PING") port.println("PONG");
      else if (word == "?" || word == "INFO") info(port);
      else if (word == "STATUS" || word == "PINS") printHardwareStatus(port);
      else if (word == "CLICK") { stopLeds(); benchClick(port); }
      else if (word == "LEDTEST") {
        if (!canLearn() || state.lockers[0].stage != Free || keyTest.port ||
            keymap4::w.port || !digits.empty()) {
          port.println("LEDTEST | Use a free practice locker with no key test or active pulse. Send STATUS.");
        } else {
          ledStart=ticks(); ledRunning=true; ledGreen=false;
          digitalWrite(STATUS_LED_PIN,LOW);
          rentalRed(true);
          port.println("LEDTEST | red only for 3 seconds. GPIO14 LOW, GPIO21 LOW. GPIO18 stays idle.");
        }
      }
      else if (word == "FIX") startLearn(port,false,false,true,true);
      else if (word == "KEYS") {
        if(!canLearn() || keymap4::w.port) port.println("KEYS | practice only. Send STOP first and wait for idle output.");
        else {
          clearPad(); keyTest=KeyTest{&port,ticks(),99};
          port.println("KEYS | no PIN entry. Press 9, 1, 0, B, C separately. STOP exits. 60 s idle limit.");
        }
      }
      else if (word == "CHECK") {
        port.println("LockerLab | FULL 4x4 | GPIO11 + LCD | practice setup");
        if(canLearn() && !keyTest.port) {
          clearPad();
#if LOCKER_USE_LCD
          lastScreen=nullptr;
#endif
          lcdTest(port,true);
        }
        startLearn(port,false,false,true);
      }
      else if (word == "LCDTEST") lcdTest(port);
      else if (word == "RAW") startLearn(port,false,true);
      else if (word == "MAPKEYS") startLearn(port,false);
      else if (word == "DEFAULTKEYS") startLearn(port,true);
      else if (word == "KEYTEST") beginKeyTest(port);
      else if (word == "STOP") {
        stopLeds();
        clearPad();
#if LOCKER_USE_LCD
        if (!outputs[0].pulseEnd) { testDisplayEnd=0; lastScreen=nullptr; }
#endif
        if (keymap4::w.port) {
          keymap4::finish("Keypad test cancelled. Saved mapping unchanged.");
#if LOCKER_USE_LCD
          lastScreen=nullptr;
#endif
        }
        else if (keyTest.port) endKeyTest("KEYTEST stopped. Normal entry restored.");
        else port.println("No keypad test running.");
      }
      else if (word == "HELP") port.println("LEDTEST = red GPIO14 then green GPIO21. CLICK = 1s empty practice relay test. FIX = upper 12 keys. KEYS = key monitor. CHECK = LCD + all 16 keys in practice. PING = connection test. INFO or ? = Wi-Fi/admin details. STATUS = GPIO/output state. LCDTEST = show test text. RAW = read GPIO pairs. MAPKEYS = learn PIN keys. DEFAULTKEYS = restore wiring defaults. KEYTEST = check 16 keys. STOP = exit test.");
      else port.println("Unknown command. Send HELP.");
    }
  }
  input.text.clear();
  input.tooLong = false;
}

void pollConsole(Stream& port, ConsoleLine& input, uint64_t now) {
  // A bounded read leaves time for the keypad and web server.
  for (int count = 0; count < 48 && port.available(); ++count) {
    int c = port.read();
    if (c < 0) break;
    input.lastByte = now;
    if (c == '\r' || c == '\n') { finishCommand(port, input); continue; }
    if (c == '\t') c = ' ';
    if (c < 32 || c > 126 || input.tooLong) continue;
    if (input.text.size() == 32) { input.tooLong = true; continue; }
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    input.text += static_cast<char>(c);
  }
  // Arduino IDE with "No line ending" still sends the text when Enter is pressed.
  if ((!input.text.empty() || input.tooLong) && now - input.lastByte >= 350)
    finishCommand(port, input);
}

void beginConsole() {
  Serial0.begin(115200);
  const char* greeting = "Locker Labs | EXHIBITION | red GPIO14, green GPIO21. STATUS, LEDTEST, LCDTEST or ? for admin.";
  Serial0.println(greeting);
#ifdef LOCKER_USB_PORT
  LOCKER_USB_PORT.begin(115200);
  LOCKER_USB_PORT.println(greeting);
#endif
}
}  // namespace

void beginStation() {
  beginConsole();
  startHardware();
#if LOCKER_USE_LCD
  lastStage=Free; relocked=false; lastScreen=nullptr;
  testDisplayEnd=ticks()+1400;
  retryScreenAt=ticks()+1600;
#endif
  startKeypad();
  eventLog->println("LockerLab | AUTO 6 | Enter six digits. No # required. Clear with *.");
  const IPAddress ip(192,168,4,1);
  if (!WiFi.mode(WIFI_AP) || !WiFi.softAPConfig(ip, ip, IPAddress(255,255,255,0)) ||
      !WiFi.softAP(WIFI_NAME, WIFI_PASSWORD)) {
    eventLog->println("Station Wi-Fi failed to start. Check the board target and reset.");
    return;
  }
  adminPassword = randomHex(2);
  storageOK = load();
#if LOCKER_USE_LCD
  lastStage=state.lockers[0].stage;
#endif
  if (storageOK) {keymap4::loadMap(prefs); keymap4::describe(*eventLog);}
  if (!storageOK) eventLog->println("Error reading station storage. Bookings are paused.");
  static const char* headers[] = {"Cookie", "Origin", "X-Locker-Action", "Authorization"};
  web.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
  web.on("/", HTTP_GET, page);
  web.on("/dashboard", HTTP_GET, page);
  web.on("/admin", HTTP_GET, [] { if (admin()) page(); });
  web.on("/admin/", HTTP_GET, [] { if (admin()) page(); });
  web.on("/font.css", HTTP_GET, [] { web.send_P(200, "text/css; charset=utf-8", FONT_CSS); });
  web.on("/station.css", HTTP_GET, [] { web.send_P(200, "text/css; charset=utf-8", WEB_STYLE); });
  web.on("/station.js", HTTP_GET, [] { web.send_P(200, "application/javascript; charset=utf-8", WEB_APP); });
  web.on("/api/status", HTTP_GET, publicStatus);
  web.on("/api/me", HTTP_GET, myBooking);
  web.on("/api/reserve", HTTP_POST, reserve);
  web.on("/api/submit", HTTP_POST, submitReference);
  web.on("/api/drop", HTTP_POST, dropUnpaid);
  web.on("/api/unlock", HTTP_POST, unlock);
  web.on("/admin/data", HTTP_GET, adminData);
  web.on("/admin/clock", HTTP_POST, syncClock);
  web.on("/admin/decision", HTTP_POST, decision);
  web.on("/admin/receiver", HTTP_POST, changeWallet);
  web.onNotFound([] { error(404, "Open the user page, dashboard or admin page."); });
  web.begin(); serving = true; info(*eventLog);
}
void serviceStation() {
  const auto now = ticks();
  pollConsole(Serial0, uartLine, now);
#ifdef LOCKER_USB_PORT
  pollConsole(LOCKER_USB_PORT, usbLine, now);
#endif
  if (serving) serviceKeypad(ticks());
  serviceOutputs();
  if (serving) { recordExpiry(); web.handleClient(); }
  // The next iteration immediately picks up changes made in the browser.
  delay(2);
}
