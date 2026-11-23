#include "mask.h"
#include <LittleFS.h>
#include <SD.h>
#include <math.h>
#include <mutex>
#include "mask_profiles.h"
#include "pico_link.h"
#include "store.h"

namespace mask {
namespace {
constexpr const char* CUR_FILE = "/cfg/mask.json";
constexpr const char* PROF_FILE = "/cfg/profiles.json";
constexpr const char* BUILTIN_FILE = "/cfg/builtin.json";  // built-in profiles already offered ("maker|model")
constexpr size_t MAX_PROFILES = 60;

// Measuring range of the dark state. The Pico reports the light state as i_l_na in 27k-range counts converted to nA
// (VREF 3.0 V, 12 bit, Rf 27k); the dark state is read on SIG_HI (x101), in the 27k range when the capture started
// there or switched to it. Below DARK_MIN_COUNTS above the zero the offset and the ADC steps decide the value and
// the reading comes out lighter than the filter is (at ~30 uA light current: from about DIN 11.5 with light state 2).
constexpr float NA_TO_COUNTS = 27000.0f / (3.0f / 4096.0f) * 1e-9f;
constexpr float G_HL = 101.0f, K_RF = 10.0f;
constexpr float DARK_MIN_COUNTS = 10.0f;

std::mutex mtx;  // the web task writes, the main loop reads
JsonDocument cur;
JsonDocument profs;
bool cur_dirty = false, prof_dirty = false;
volatile uint32_t ver = 1;

String clip(const char* s, size_t n) {
  String r = s ? s : "";
  r.trim();
  if (r.length() > n) r = r.substring(0, n);
  return r;
}

float num(JsonVariantConst v, float lo, float hi) {
  const float x = v | 0.0f;
  return isfinite(x) && x >= lo && x <= hi ? x : 0.0f;
}

void copy_range(JsonVariantConst in, JsonObject out, const char* key, float lo, float hi) {
  JsonArrayConst a = in[key];
  if (a.size() != 2) return;
  const float a0 = num(a[0], lo, hi), a1 = num(a[1], lo, hi);
  if (a0 <= 0 && a1 <= 0) return;
  JsonArray r = out[key].to<JsonArray>();
  r.add(a0);
  r.add(a1);
}

void clean_profile(JsonVariantConst in, JsonObject o) {
  o["maker"] = clip(in["maker"], 32);
  o["model"] = clip(in["model"], 48);
  if (in["art"].is<const char*>()) o["art"] = clip(in["art"], 24);
  if (const float d = num(in["din_light"], 1.0f, 6.0f)) o["din_light"] = d;
  copy_range(in, o, "auto", 1.0f, 16.0f);
  copy_range(in, o, "manual", 1.0f, 16.0f);
  if (const float t = num(in["ts_max_us"], 1.0f, 100000.0f)) o["ts_max_us"] = (int)lroundf(t);
  if (const float t = num(in["ts55_us"], 1.0f, 100000.0f)) o["ts55_us"] = (int)lroundf(t);
  copy_range(in, o, "delay_s", 0.0f, 60.0f);
  if (in["en379"].is<const char*>()) o["en379"] = clip(in["en379"], 16);
  if (in["iso16321"].is<const char*>()) o["iso16321"] = clip(in["iso16321"], 16);
  if (in["note"].is<const char*>()) o["note"] = clip(in["note"], 120);
}

bool load(const char* path, JsonDocument& d) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  const bool ok = !deserializeJson(d, f);
  f.close();
  return ok;
}

void save(const char* path, JsonDocument& d) {
  File f = LittleFS.open(path, "w");
  if (!f) return;
  serializeJson(d, f);
  f.close();
  if (!store.on_card()) return;
  File b = SD.open(path, "w");  // a copy on the card, restored when LittleFS is empty (e.g. new partitions)
  if (!b) return;
  serializeJson(d, b);
  b.close();
}

// The card keeps a copy of /cfg: an empty LittleFS takes it back, otherwise the card copy is refreshed.
void sync_card() {
  if (!store.on_card()) return;
  if (!SD.exists("/cfg")) SD.mkdir("/cfg");
  for (const char* p : {CUR_FILE, PROF_FILE, BUILTIN_FILE}) {
    if (LittleFS.exists(p)) Store::copy(LittleFS, SD, p);
    else if (SD.exists(p) && Store::copy(SD, LittleFS, p)) Serial.printf("mask: %s restored from the card\n", p);
  }
}

bool same(const char* a, const char* b) { return a && b && !strcasecmp(a, b); }

String key_of(JsonVariantConst p) {
  String k = String((const char*)(p["maker"] | "")) + "|" + (const char*)(p["model"] | "");
  k.toLowerCase();
  return k;
}

// Built-in profiles of this firmware that were never offered before are appended once; a profile the user
// changed stays as it is, and one the user deleted does not come back. A device without builtin.json (first
// start, or profiles saved by older firmware) counts every built-in profile as new.
void add_builtin() {
  JsonDocument d, seen;
  deserializeJson(d, DEFAULT_PROFILES);
  if (!load(BUILTIN_FILE, seen) || !seen.is<JsonArray>()) seen.to<JsonArray>();
  JsonArray offered = seen.as<JsonArray>();
  JsonArray a = profs.as<JsonArray>();
  bool changed = false;
  for (JsonVariantConst p : d.as<JsonArrayConst>()) {
    const String k = key_of(p);
    bool was_offered = false;
    for (JsonVariantConst s : offered)
      if (k == (const char*)(s | "")) was_offered = true;
    if (was_offered) continue;
    offered.add(k);
    changed = true;
    bool present = false;
    for (JsonVariantConst q : a)
      if (same(q["maker"], p["maker"]) && same(q["model"], p["model"])) present = true;
    if (!present && a.size() < MAX_PROFILES) {
      clean_profile(p, a.add<JsonObject>());
      prof_dirty = true;
    }
  }
  if (prof_dirty) {  // before builtin.json, so a restart in between cannot lose the new profiles
    save(PROF_FILE, profs);
    prof_dirty = false;
  }
  if (changed) save(BUILTIN_FILE, seen);
}
}  // namespace

void sanitize(JsonVariantConst in, JsonDocument& out) {
  out.clear();
  JsonObject o = out.to<JsonObject>();
  for (const char* k : {"maker", "model", "art", "sn"}) {
    const String s = clip(in[k], k[0] == 'm' && k[1] == 'o' ? 48 : 32);
    if (s.length()) o[k] = s;
  }
  const String owner = clip(in["owner"], 64);  // the customer who owns the mask
  if (owner.length()) o["owner"] = owner;
  if (const float d = num(in["din_light"], 1.0f, 6.0f)) o["din_light"] = d;
  if (const float s = num(in["shade_set"], 1.0f, 16.0f)) o["shade_set"] = s;
  if (const float t = num(in["ts_max_us"], 1.0f, 100000.0f)) o["ts_max_us"] = (int)lroundf(t);
  const String note = clip(in["note"], 200);
  if (note.length()) o["note"] = note;
}

void begin() {
  if (!LittleFS.exists("/cfg")) LittleFS.mkdir("/cfg");
  sync_card();
  std::lock_guard<std::mutex> l(mtx);
  if (!load(CUR_FILE, cur) || !cur.is<JsonObject>()) cur.to<JsonObject>();
  if (!load(PROF_FILE, profs) || !profs.is<JsonArray>()) {
    profs.to<JsonArray>();
    prof_dirty = true;
  }
  add_builtin();
}

void loop() {
  if (!cur_dirty && !prof_dirty) return;
  if (pico.busy() || store.recording()) return;
  std::lock_guard<std::mutex> l(mtx);
  if (cur_dirty) save(CUR_FILE, cur);
  if (prof_dirty) save(PROF_FILE, profs);
  cur_dirty = prof_dirty = false;
}

void current(JsonDocument& out) {
  std::lock_guard<std::mutex> l(mtx);
  out.set(cur);
}

bool set_current(JsonVariantConst in) {
  JsonDocument d;
  sanitize(in, d);
  std::lock_guard<std::mutex> l(mtx);
  cur.set(d);
  cur_dirty = true;
  ver = ver + 1;
  return true;
}

uint32_t version() { return ver; }

void profiles(JsonDocument& out) {
  std::lock_guard<std::mutex> l(mtx);
  out.set(profs);
}

bool save_profile(JsonVariantConst in) {
  JsonDocument d;
  clean_profile(in, d.to<JsonObject>());
  const char* maker = d["maker"] | "";
  const char* model = d["model"] | "";
  if (!*model) return false;
  std::lock_guard<std::mutex> l(mtx);
  JsonArray a = profs.as<JsonArray>();
  for (JsonObject p : a) {
    if (same(p["maker"], maker) && same(p["model"], model)) {
      p.clear();
      for (JsonPairConst kv : d.as<JsonObjectConst>()) p[kv.key()] = kv.value();
      prof_dirty = true;
      ver = ver + 1;
      return true;
    }
  }
  if (a.size() >= MAX_PROFILES) return false;
  a.add(d.as<JsonObjectConst>());
  prof_dirty = true;
  ver = ver + 1;
  return true;
}

bool delete_profile(const char* maker, const char* model) {
  std::lock_guard<std::mutex> l(mtx);
  JsonArray a = profs.as<JsonArray>();
  for (size_t i = 0; i < a.size(); i++) {
    if (same(a[i]["maker"], maker) && same(a[i]["model"], model)) {
      a.remove(i);
      prof_dirty = true;
      ver = ver + 1;
      return true;
    }
  }
  return false;
}

void evaluate(JsonDocument& r, JsonVariantConst m, uint32_t ts_default) {
  // start again from the Pico's own values (a stored result may have been evaluated before)
  if (!strcmp(r["din_src"] | "", "known")) {
    if (!r["din_l_cal"].isNull()) {
      r["din_l"] = r["din_l_cal"];
      r["din_d"] = r["din_d_cal"];
    } else {
      r.remove("din_l");
      r.remove("din_d");
    }
  }
  r.remove("din_l_cal");
  r.remove("din_d_cal");
  r.remove("din_src");
  r.remove("eval");
  r.remove("dark_over");
  r.remove("d_od_max");
  r.remove("din_d_min");
  const char* type = r["type"] | "";
  if (strcmp(type, "darken") && strcmp(type, "cycle")) return;  // the combined test has the darkening too

  const float d_od = r["stats"]["d_od"][0] | NAN;
  const float known = m["din_light"] | 0.0f;
  if (known > 0 && isfinite(d_od)) {
    if (!r["din_l"].isNull()) {
      r["din_l_cal"] = r["din_l"];
      r["din_d_cal"] = r["din_d"];
    }
    r["din_l"] = known;
    r["din_d"] = roundf((known + 7.0f / 3.0f * d_od) * 100.0f) / 100.0f;
    r["din_src"] = "known";
  } else if (!r["din_l"].isNull()) {
    r["din_src"] = "cal";
  }

  // dark state darker than the tester can read: only a lower bound for the shade
  bool over = false;
  const float i_l = r["i_l_na"] | 0.0f;
  if (i_l > 0 && isfinite(d_od)) {
    const bool tail_27k = !strcmp(r["range"] | "", "27k") || (r["range_switch"] | false);
    const float light = i_l * NA_TO_COUNTS * G_HL / (tail_27k ? 1.0f : K_RF);  // light state in SIG_HI counts
    const float od_max = log10f(light / DARK_MIN_COUNTS);
    if (d_od > od_max) {
      over = true;
      r["dark_over"] = true;
      r["d_od_max"] = roundf(od_max * 1000.0f) / 1000.0f;
      const float din_l = r["din_l"] | NAN;
      if (isfinite(din_l)) r["din_d_min"] = roundf((din_l + 7.0f / 3.0f * od_max) * 100.0f) / 100.0f;
    }
  }

  JsonDocument e;
  const float set = m["shade_set"] | 0.0f;
  const float din_d = r["din_d"] | NAN;
  if (set > 0) {
    e["shade_set"] = set;
    if (isfinite(din_d) && !over) e["shade_ok"] = fabsf(din_d - set) <= 0.5f;
  }
  uint32_t ts_max = m["ts_max_us"] | 0;
  if (!ts_max) ts_max = ts_default;
  const float ts = r["stats"]["ts"][0] | NAN;
  if (ts_max) {
    e["ts_max"] = ts_max;
    if (isfinite(ts)) e["ts_ok"] = ts <= (float)ts_max;
  }
  if (e.size()) r["eval"] = e;
}
}  // namespace mask
