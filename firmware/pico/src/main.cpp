// ADF tester - Raspberry Pi Pico: capture, IR and white LED control, analysis.
// Protocol: JSON lines on Serial1 (ESP32, 921600) and USB (terminal). See firmware/README.md.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Updater.h>
#include "capture.h"
#include "hw.h"
#include "measure.h"
#include "proto.h"
#include "settings.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

namespace {
constexpr uint32_t START_ARM_MS = 500;  // START must be released this long after the start before it counts
constexpr uint32_t BTN_EXT_MS = 1000;   // with btn_ext: how long START waits for the ESP32's button_ack

// btn_ext (from the ESP32, not stored): START only reports {"ev":"button","ext":true} and the ESP32 starts the
// measurement itself, e.g. after it has switched the room light off. Without a button_ack within BTN_EXT_MS (old
// or stuck ESP32 firmware) the Pico measures on its own as before. A Pico restart clears it.
bool btn_ext = false;
uint32_t btn_wait = 0;  // START released at this time, ack still due

const char* gain_name(GainMode g) { return g == GainMode::Hi ? "hi" : g == GainMode::Lo ? "lo" : "auto"; }
const char* btn_name(BtnAction b) {
  return b == BtnAction::Open ? "open" : b == BtnAction::Threshold ? "threshold" : b == BtnAction::Cycle ? "cycle" : "darken";
}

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
  out::raw(",\"settle_ms\":");
  out::rawi(cfg.settle_ms);
  out::raw(cfg.leds_off ? ",\"leds_off\":true" : ",\"leds_off\":false");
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
  if (d["settle_ms"].is<int>()) cfg.settle_ms = d["settle_ms"];
  if (d["leds_off"].is<bool>()) cfg.leds_off = d["leds_off"];
  if (d["gain"].is<const char*>()) {
    const char* g = d["gain"];
    cfg.gain = !strcmp(g, "hi") ? GainMode::Hi : !strcmp(g, "lo") ? GainMode::Lo : GainMode::Auto;
  }
  if (d["btn"].is<const char*>()) {
    const char* b = d["btn"];
    cfg.btn = !strcmp(b, "open")        ? BtnAction::Open
              : !strcmp(b, "threshold") ? BtnAction::Threshold
              : !strcmp(b, "cycle")     ? BtnAction::Cycle
                                        : BtnAction::Darken;
  }
  settings_clamp();
  settings_save();
}

void send_status() {
  out::begin("status");
  out::str("state", live_active() ? "live" : "idle");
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

// Measurements block loop(), so the heartbeat LED keeps whatever state it had; with leds_off it is dark.
void sensor_busy() {
  if (cfg.leds_off) status_led(false);
  ready(false);
}

void run_action(BtnAction a) {
  btn_wait = 0;
  live_stop("measure");  // also when START is pressed during the live view
  sensor_busy();
  if (a == BtnAction::Open) measure_open();
  else if (a == BtnAction::Threshold) measure_threshold();
  else if (a == BtnAction::Cycle) measure_cycle();
  else measure_darken();
  out::begin("done");
  out::end();
  ready(true);
}

// --- firmware update from the ESP32 -------------------------------------------------------------
// fw_begin {size} -> fw_data {off, d: base64} in order -> fw_end {md5}; every step answers {"ev":"fw","off":n}.
// Updater writes firmware.bin to LittleFS; after the MD5 check the OTA bootloader installs it on restart.
uint32_t fw_size = 0, fw_off = 0;

int b64_val(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

size_t b64_decode(const char* in, uint8_t* out, size_t cap) {
  size_t n = 0;
  uint32_t acc = 0;
  int bits = 0;
  for (; *in && *in != '='; in++) {
    const int v = b64_val(*in);
    if (v < 0) continue;
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (n < cap) out[n++] = (uint8_t)(acc >> bits);
    }
  }
  return n;
}

void fw_answer(const char* error = nullptr) {
  out::begin("fw");
  if (error) out::str("error", error);
  out::num("off", (int32_t)fw_off);
  out::end();
}

void fw_command(const char* cmd, JsonDocument& d) {
  if (!strcmp(cmd, "fw_begin")) {
    fw_size = d["size"] | 0;
    fw_off = 0;
    if (!Update.begin(fw_size)) return fw_answer("begin");
    fw_answer();
  } else if (!strcmp(cmd, "fw_data")) {
    if ((uint32_t)(d["off"] | 0) != fw_off) return fw_answer();  // out of step: tell where we are
    uint8_t buf[512];
    const size_t n = b64_decode(d["d"] | "", buf, sizeof buf);
    if (Update.write(buf, n) != n) return fw_answer("write");
    fw_off += n;
    fw_answer();
  } else if (!strcmp(cmd, "fw_end")) {
    Update.setMD5(d["md5"] | "");
    if (fw_off != fw_size || !Update.end()) return fw_answer("md5");
    out::begin("fw");
    out::boolean("done", true);
    out::end();
    delay(100);
    rp2040.reboot();
  }
}

void handle(JsonDocument& d) {
  const char* cmd = d["cmd"] | "";
  if (!strcmp(cmd, "button_ack")) {
    btn_wait = 0;  // the ESP32 starts the measurement itself
    return;
  }
  if (!strcmp(cmd, "btn_ext")) {
    btn_ext = d["on"] | false;
    if (!btn_ext) btn_wait = 0;
    return;
  }
  // the live view gives way to everything that uses the sensor, the LEDs or the flash
  if (live_active() && strcmp(cmd, "live") && strcmp(cmd, "status") && strcmp(cmd, "ping") && strcmp(cmd, "config") &&
      strcmp(cmd, "get_config"))
    live_stop(cmd);
  if (!strncmp(cmd, "fw_", 3)) return fw_command(cmd, d);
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
  } else if (!strcmp(cmd, "live")) {
    live_cmd(d["wled"].is<bool>(), d["wled"] | false, d["gain"] | "", d["flash"] | false, d["stop"] | false);
  } else if (!strcmp(cmd, "light")) {
    sensor_busy();
    measure_light();
    ready(true);
  } else if (!strcmp(cmd, "calibrate")) {
    sensor_busy();
    measure_calibrate();
    ready(true);
  } else if (!strcmp(cmd, "darken")) {
    run_action(BtnAction::Darken);
  } else if (!strcmp(cmd, "open")) {
    run_action(BtnAction::Open);
  } else if (!strcmp(cmd, "threshold")) {
    run_action(BtnAction::Threshold);
  } else if (!strcmp(cmd, "cycle")) {
    run_action(BtnAction::Cycle);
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
  live_tick();

  // START (SW1, enclosure button J8 or ESP32 GP10), debounced. It counts only after the line has been released for
  // START_ARM_MS since the start: on a slow power-up the Pico runs before the ESP32 has its 3.3 V, and the input
  // protection of the unpowered GP10 pulls START low through R20, which started a measurement at every power-on.
  static uint32_t pressed_since = 0, released_since = 0;
  static bool armed = false;
  if (!armed) {
    if (start_pressed()) released_since = 0;
    else if (!released_since) released_since = millis() | 1;
    else if (millis() - released_since >= START_ARM_MS) armed = true;
  } else if (start_pressed()) {
    if (!pressed_since) pressed_since = millis() | 1;
    if (millis() - pressed_since > 30) {
      out::begin("button");
      out::str("act", btn_name(cfg.btn));
      if (btn_ext) out::boolean("ext", true);
      out::end();
      if (!btn_ext) run_action(cfg.btn);
      while (start_pressed()) delay(5);
      if (btn_ext) btn_wait = millis() | 1;  // from the release: the ack may wait in the buffer while START is held
      pressed_since = 0;
    }
  } else {
    pressed_since = 0;
  }
  if (btn_wait && millis() - btn_wait >= BTN_EXT_MS) {  // no answer from the ESP32: measure as without it
    btn_wait = 0;
    run_action(cfg.btn);
  }

  // heartbeat on the on-board LED (dark during the live view with leds_off)
  status_led(!(cfg.leds_off && live_active()) && (millis() & 1023) < 40);
}
