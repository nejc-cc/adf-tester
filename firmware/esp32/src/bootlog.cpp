#include "bootlog.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>

namespace bootlog {
namespace {
constexpr int N = 8;  // starts kept
constexpr uint32_t RUNNING_MS = 10000;

struct Entry {
  uint32_t n;      // start number, 0 = empty
  uint8_t reason;  // esp_reset_reason_t
  uint8_t stage;   // Stage reached
  uint16_t pad;
};
Entry log_[N] = {};
uint32_t count = 0;
bool running = false;

// one small blob: a few ms per write, about ten writes per start
void save(bool with_count) {
  Preferences p;
  if (!p.begin("boot", false)) return;
  if (with_count) p.putUInt("n", count);
  p.putBytes("log", log_, sizeof log_);
  p.end();
}

const char* reason_name(uint8_t r) {
  switch ((esp_reset_reason_t)r) {
    case ESP_RST_POWERON: return "power";  // also the RST button: it drives CHIP_PU like a power-on
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "usb";
    case ESP_RST_EXT: return "ext";
    default: return "other";
  }
}

const char* stage_name(uint8_t s) {
  static const char* const names[] = {"", "start", "fs", "store", "mask", "net", "ambient", "ui", "web", "pico", "running"};
  return s < sizeof names / sizeof names[0] ? names[s] : "?";
}
}  // namespace

void begin() {
  Preferences p;
  if (p.begin("boot", true)) {  // fails only on the very first start (no namespace yet)
    count = p.getUInt("n", 0);
    if (p.getBytesLength("log") == sizeof log_) p.getBytes("log", log_, sizeof log_);
    p.end();
  }
  const Entry& prev = log_[count % N];
  if (count && prev.n == count)
    Serial.printf("boot: previous start #%u (%s) reached %s\n", (unsigned)prev.n, reason_name(prev.reason), stage_name(prev.stage));
  count++;
  log_[count % N] = {count, (uint8_t)esp_reset_reason(), START, 0};
  save(true);
}

void stage(Stage s) {
  log_[count % N].stage = s;
  save(false);
}

void loop() {
  if (!running && millis() >= RUNNING_MS) {
    running = true;
    stage(RUNNING);
  }
}

const char* reason() { return reason_name(esp_reset_reason()); }

void to_json(JsonArray a) {
  for (uint32_t k = count; k > 0 && k + N > count; k--) {
    const Entry& e = log_[k % N];
    if (e.n != k) continue;
    JsonObject o = a.add<JsonObject>();
    o["n"] = e.n;
    o["reason"] = reason_name(e.reason);
    o["stage"] = stage_name(e.stage);
  }
}
}  // namespace bootlog
