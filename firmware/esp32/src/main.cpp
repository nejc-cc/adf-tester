// ADF tester - ESP32-S3-Zero: WiFi, web UI, Nextion, ambient sensor, measurement storage.
// The Pico does all time-critical work; this side records its events and shows them. See firmware/README.md.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "ambient.h"
#include "bootlog.h"
#include "mail.h"
#include "mask.h"
#include "net.h"
#include "ota.h"
#include "pico_link.h"
#include "pins.h"
#include "roomlight.h"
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

// RGB LED: the status colour, or dark while the Pico uses the sensor and its setting leds_off is on
// (a test whether the LEDs disturb the reading)
uint8_t led_rgb[3] = {0, 0, 0};
bool led_dark = false;
bool leds_off = false;  // from the Pico config
bool live_on = false;   // the Pico streams the live sensor view

// READY low covers everything that uses the sensor (also light and calibrate), busy and live the rest
bool sensor_in_use() { return live_on || pico.busy() || !pico.ready(); }

void led_show() {
  if (led_dark) rgbLedWrite(pin::RGB_LED, 0, 0, 0);
  else rgbLedWrite(pin::RGB_LED, led_rgb[0], led_rgb[1], led_rgb[2]);
}
void led(uint8_t r, uint8_t g, uint8_t b) {
  led_rgb[0] = r;
  led_rgb[1] = g;
  led_rgb[2] = b;
  led_show();
}
void led_quiet(bool dark) {
  if (dark == led_dark) return;
  led_dark = dark;
  led_show();
}
void led_update() { led_quiet(leds_off && sensor_in_use()); }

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
  JsonDocument m;
  mask::current(m);
  d["mask"] = m;
  roomlight::meta(d);  // whether the room light was switched off for it
  String s;
  serializeJson(d, s);
  return s;
}

void on_pico_event(const char* line, JsonDocument& ev) {
  if (ota::on_pico_event(ev)) return;  // Pico firmware transfer, not for the UI
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "config")) leds_off = ev["cfg"]["leds_off"] | false;
  else if (!strcmp(e, "live")) live_on = true;
  else if (!strcmp(e, "live_end") || !strcmp(e, "hello")) live_on = false;
  if (leds_off && sensor_in_use()) led_quiet(true);  // before a colour change, so it does not flash
  if (!strcmp(e, "busy")) {
    const char* what = ev["what"] | "darken";
    store.start(what, meta_json(what));
    have_result = false;
    led(0, 0, 40);
  } else if (!strcmp(e, "curve")) {
    store.append(line);
    store.add_curve(ev);
  } else if (!strcmp(e, "result")) {
    // the mask-dependent evaluation goes into the line itself: stored, sent to the web page and shown
    JsonDocument m;
    mask::current(m);
    mask::evaluate(ev, m, ui::ts_limit());
    String aug;
    serializeJson(ev, aug);
    store.append(aug.c_str());
    last_result.set(ev);
    have_result = true;
    web::broadcast(aug.c_str());
    ui::on_pico_event(ev);
    return;
  } else if (!strcmp(e, "error") || !strcmp(e, "step") || !strcmp(e, "progress")) {
    store.append(line);
    if (!strcmp(e, "error")) led(40, 0, 0);
  } else if (!strcmp(e, "done")) {
    if (store.recording()) {
      if (store.finish(have_result ? &last_result : nullptr)) {
        String saved = "{\"ev\":\"saved\",\"id\":" + String(store.current_id()) + "}";
        web::broadcast(saved.c_str());
        ui::on_saved(store.current_id());
      } else {  // e.g. the card was pulled out: shown like a Pico error
        JsonDocument err;
        err["ev"] = "error";
        err["code"] = "save";
        err["msg"] = store.on_card() ? "Meritve ni bilo mogoče shraniti: preveri kartico SD."
                                     : "Meritve ni bilo mogoče shraniti: pomnilnik je poln?";
        String s;
        serializeJson(err, s);
        web::broadcast(s.c_str());
        ui::on_pico_event(err);
      }
    }
    led(0, 20, 0);
  }
  led_update();
  web::broadcast(line);
  ui::on_pico_event(ev);
  roomlight::on_pico_event(ev);  // START handed over by the Pico (after the display woke up), Pico restarts
}
}  // namespace

void setup() {
  Serial.begin(115200);
  led(20, 10, 0);
  bootlog::begin();
  bootlog::stage(bootlog::FS);
  LittleFS.begin(true);
  bootlog::stage(bootlog::STORE);
  store.begin();
  roomlight::begin();  // Home Assistant settings (address and token also from ha.txt on the card)
  mail::begin();       // SMTP settings and recipients from the card
  bootlog::stage(bootlog::MASK);
  mask::begin();
  bootlog::stage(bootlog::NET);
  net::begin();
  bootlog::stage(bootlog::AMBIENT);
  ambient.begin();
  bootlog::stage(bootlog::UI);
  ui::begin();
  bootlog::stage(bootlog::WEB);
  web::begin();
  bootlog::stage(bootlog::PICO);
  pico.begin(on_pico_event);
}

void loop() {
  bootlog::loop();
  pico.loop();
  led_update();
  ui::loop();
  ambient.loop();
  net::loop();
  web::loop();
  mail::loop();
  roomlight::loop();
  ota::loop();
  mask::loop();
  // ask the Pico for its status (cassette temperature) while idle
  if ((int32_t)(millis() - next_status) >= 0) {
    next_status = millis() + 10000;
    if (!pico.busy()) pico.send("{\"cmd\":\"status\"}");
  }
}
