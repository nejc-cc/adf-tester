// ADF tester - Raspberry Pi Pico: capture, IR and white LED control, analysis.
// Protocol: JSON lines on Serial1 (ESP32, 921600) and USB (terminal). See firmware/README.md.
#include <Arduino.h>
#include <ArduinoJson.h>
#include "capture.h"
#include "hw.h"
#include "measure.h"
#include "proto.h"
#include "settings.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

namespace {
const char* gain_name(GainMode g) { return g == GainMode::Hi ? "hi" : g == GainMode::Lo ? "lo" : "auto"; }
const char* btn_name(BtnAction b) { return b == BtnAction::Open ? "open" : b == BtnAction::Threshold ? "threshold" : "darken"; }

void send_config() {
  out::begin("config");
  out::key("cfg");
  out::raw("{\"ir_ma\":");
  out::rawi(cfg.ir_ma);
  out::raw(",\"mod_hz\":");
  out::rawi(cfg.mod_hz);
  out::raw(",\"mod_duty\":");
  out::rawi(cfg.mod_duty);
  out::raw(",\"reps\":");
  out::rawi(cfg.reps);
  out::raw(cfg.ets ? ",\"ets\":true" : ",\"ets\":false");
  out::raw(",\"cap_ms\":");
  out::rawi(cfg.cap_ms);
  out::raw(",\"rf_sw_ms\":");
  out::rawi(cfg.rf_sw_ms);
  out::raw(",\"gain\":\"");
  out::raw(gain_name(cfg.gain));
  out::raw("\",\"hold_ms\":");
  out::rawi(cfg.hold_ms);
  out::raw(",\"open_ms\":");
  out::rawi(cfg.open_ms);
  out::raw(",\"btn\":\"");
  out::raw(btn_name(cfg.btn));
  out::raw("\"}");
  out::end();
}

void apply_config(JsonDocument& d) {
  if (d["ir_ma"].is<int>()) cfg.ir_ma = d["ir_ma"];
  if (d["mod_hz"].is<int>()) cfg.mod_hz = d["mod_hz"];
  if (d["mod_duty"].is<int>()) cfg.mod_duty = d["mod_duty"];
  if (d["reps"].is<int>()) cfg.reps = d["reps"];
  if (d["ets"].is<bool>()) cfg.ets = d["ets"];
  if (d["cap_ms"].is<int>()) cfg.cap_ms = d["cap_ms"];
  if (d["rf_sw_ms"].is<int>()) cfg.rf_sw_ms = d["rf_sw_ms"];
  if (d["hold_ms"].is<int>()) cfg.hold_ms = d["hold_ms"];
  if (d["open_ms"].is<int>()) cfg.open_ms = d["open_ms"];
  if (d["gain"].is<const char*>()) {
    const char* g = d["gain"];
    cfg.gain = !strcmp(g, "hi") ? GainMode::Hi : !strcmp(g, "lo") ? GainMode::Lo : GainMode::Auto;
  }
  if (d["btn"].is<const char*>()) {
    const char* b = d["btn"];
    cfg.btn = !strcmp(b, "open") ? BtnAction::Open : !strcmp(b, "threshold") ? BtnAction::Threshold : BtnAction::Darken;
  }
  settings_clamp();
  settings_save();
}

void send_status() {
  out::begin("status");
  out::str("state", "idle");
  out::str("fw", FW_VERSION);
  out::fnum("ntc_c", ntc_celsius(), 1);
  out::boolean("cal", cal.valid);
  out::fnum("iopen_na", cal.valid ? cal.iopen_na : NAN, 1);
  out::end();
}

void send_raw(uint32_t from, uint32_t n) {
  if (from >= CAP_MAX) from = 0;
  if (n > 1000) n = 1000;
  if (from + n > CAP_MAX) n = CAP_MAX - from;
  out::begin("raw");
  out::num("from", from);
  out::key("d");
  out::raw("[");
  for (uint32_t i = 0; i < n; i++) {
    if (i) out::raw(",");
    out::rawi(cap_buf[from + i] & 0x0FFF);
  }
  out::raw("]");
  out::end();
}

void run_action(BtnAction a) {
  ready(false);
  if (a == BtnAction::Open) measure_open();
  else if (a == BtnAction::Threshold) measure_threshold();
  else measure_darken();
  out::begin("done");
  out::end();
  ready(true);
}

void handle(JsonDocument& d) {
  const char* cmd = d["cmd"] | "";
  if (!strcmp(cmd, "ping")) {
    out::begin("pong");
    out::str("fw", FW_VERSION);
    out::end();
  } else if (!strcmp(cmd, "status")) {
    send_status();
  } else if (!strcmp(cmd, "config")) {
    apply_config(d);
    send_config();
  } else if (!strcmp(cmd, "get_config")) {
    send_config();
  } else if (!strcmp(cmd, "light")) {
    ready(false);
    measure_light();
    ready(true);
  } else if (!strcmp(cmd, "calibrate")) {
    ready(false);
    measure_calibrate();
    ready(true);
  } else if (!strcmp(cmd, "darken")) {
    run_action(BtnAction::Darken);
  } else if (!strcmp(cmd, "open")) {
    run_action(BtnAction::Open);
  } else if (!strcmp(cmd, "threshold")) {
    run_action(BtnAction::Threshold);
  } else if (!strcmp(cmd, "abort")) {
    out::begin("done");
    out::end();
  } else if (!strcmp(cmd, "raw")) {
    send_raw(d["from"] | 0, d["n"] | 500);
  } else if (!strcmp(cmd, "bootsel")) {
    out::begin("bootsel");
    out::end();
    delay(50);
    rp2040.rebootToBootloader();
  } else {
    out::error("cmd", "Neznan ukaz.");
  }
}
}  // namespace

void setup() {
  hw_init();
  settings_load();
  proto_begin();
  out::begin("hello");
  out::str("fw", FW_VERSION);
  out::end();
  send_config();
  ready(true);
}

void loop() {
  JsonDocument doc;
  if (proto_poll(doc)) handle(doc);

  // START (SW1, enclosure button J8 or ESP32 GP10), debounced
  static uint32_t pressed_since = 0;
  if (start_pressed()) {
    if (!pressed_since) pressed_since = millis() | 1;
    if (millis() - pressed_since > 30) {
      out::begin("button");
      out::end();
      run_action(cfg.btn);
      while (start_pressed()) delay(5);
      pressed_since = 0;
    }
  } else {
    pressed_since = 0;
  }

  // heartbeat on the on-board LED
  status_led((millis() & 1023) < 40);
}
