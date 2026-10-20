// ADF tester - ESP32-S3-Zero: WiFi, web UI, Nextion, ambient sensor, measurement storage.
// The Pico does all time-critical work; this side records its events and shows them. See firmware/README.md.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "ambient.h"
#include "net.h"
#include "pico_link.h"
#include "pins.h"
#include "store.h"
#include "ui.h"
#include "web.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

namespace {
JsonDocument last_result;
bool have_result = false;
uint32_t next_status = 0;

void led(uint8_t r, uint8_t g, uint8_t b) { rgbLedWrite(pin::RGB_LED, r, g, b); }

String meta_json(const char* type) {
  JsonDocument d;
  d["ev"] = "meta";
  d["id"] = store.next_id();  // id that start() is about to assign
  d["type"] = type;
  d["time"] = (uint32_t)time(nullptr);
  d["fw_esp"] = FW_VERSION;
  d["fw_pico"] = pico.fw();
  if (isfinite(ambient.celsius())) d["amb_c"] = ambient.celsius();
  if (isfinite(ambient.humidity())) d["amb_rh"] = ambient.humidity();
  if (!pico.config_json().isEmpty()) {
    JsonDocument c;
    if (!deserializeJson(c, pico.config_json())) d["cfg"] = c;
  }
  String s;
  serializeJson(d, s);
  return s;
}

void on_pico_event(const char* line, JsonDocument& ev) {
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "busy")) {
    const char* what = ev["what"] | "darken";
    store.start(what, meta_json(what));
    have_result = false;
    led(0, 0, 40);
  } else if (!strcmp(e, "curve")) {
    store.append(line);
    JsonArrayConst t = ev["t"], r = ev["r"];
    const char* c = ev["c"] | "";
    const size_t n = min(t.size(), r.size());
    for (size_t i = 0; i < n && store.curve.size() < 20000; i++)
      store.curve.push_back({t[i].as<int32_t>(), r[i].as<int32_t>(), c[i] ? c[i] : 'L'});
  } else if (!strcmp(e, "result")) {
    store.append(line);
    last_result.set(ev);
    have_result = true;
  } else if (!strcmp(e, "error") || !strcmp(e, "step") || !strcmp(e, "progress")) {
    store.append(line);
    if (!strcmp(e, "error")) led(40, 0, 0);
  } else if (!strcmp(e, "done")) {
    if (store.recording()) {
      store.finish(have_result ? &last_result : nullptr);
      String saved = "{\"ev\":\"saved\",\"id\":" + String(store.current_id()) + "}";
      web::broadcast(saved.c_str());
      ui::on_saved(store.current_id());
    }
    led(0, 20, 0);
  }
  web::broadcast(line);
  ui::on_pico_event(ev);
}
}  // namespace

void setup() {
  Serial.begin(115200);
  led(20, 10, 0);
  LittleFS.begin(true);
  store.begin();
  net::begin();
  ambient.begin();
  ui::begin();
  web::begin();
  pico.begin(on_pico_event);
}

void loop() {
  pico.loop();
  ui::loop();
  ambient.loop();
  net::loop();
  web::loop();
  // ask the Pico for its status (cassette temperature) while idle
  if ((int32_t)(millis() - next_status) >= 0) {
    next_status = millis() + 10000;
    if (!pico.busy()) pico.send("{\"cmd\":\"status\"}");
  }
}
