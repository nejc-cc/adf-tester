#include "store.h"
#include <algorithm>
#include <LittleFS.h>
#include "mask.h"
#include <Preferences.h>
#include <time.h>

Store store;

namespace {
constexpr size_t MIN_FREE = 200 * 1024;  // keep this much free for the next measurement (combined test: ~180 KB)
constexpr size_t MAX_ENTRIES = 200;
constexpr size_t MAX_BYTES = 512 * 1024;  // one measurement in RAM (PSRAM); 16 slow repetitions are ~300 KB

String path_of(uint32_t id) { return "/m/" + String(id) + ".jsonl"; }

// what the history lists: results, mask and verdict
void fill_entry(JsonObject e, JsonVariantConst r, JsonVariantConst m) {
  for (const char* k : {"mask", "sn", "din_src", "shade_set", "shade_ok", "ts_ok"}) e.remove(k);
  String name = String((const char*)(m["maker"] | "")) + " " + (const char*)(m["model"] | "");
  name.trim();
  if (name.length()) e["mask"] = name;
  if (m["sn"].is<const char*>()) e["sn"] = m["sn"];
  if (r.isNull()) return;
  const char* type = r["type"] | "";
  const bool cycle = !strcmp(type, "cycle");
  if (!strcmp(type, "darken") || cycle) {
    if (cycle) {
      e["t_open50"] = r["stats"]["t_open50"][0];
      e["t_open90"] = r["stats"]["t_open90"][0];
    }
    e["ts"] = r["stats"]["ts"][0];
    e["t3x"] = r["stats"]["t3x"][0];
    e["n"] = r["stats"]["n"];
    e["din_l"] = r["din_l"];
    e["din_d"] = r["din_d"];
    e["d_od"] = r["stats"]["d_od"][0];
    if (r["din_src"].is<const char*>()) e["din_src"] = r["din_src"];
    JsonVariantConst ev = r["eval"];
    if (!ev["shade_set"].isNull()) e["shade_set"] = ev["shade_set"];
    if (!ev["shade_ok"].isNull()) e["shade_ok"] = ev["shade_ok"];
    if (!ev["ts_ok"].isNull()) e["ts_ok"] = ev["ts_ok"];
  } else if (!strcmp(type, "open")) {
    e["t_open50"] = r["t_open50"];
    e["t_open90"] = r["t_open90"];
  } else if (!strcmp(type, "threshold")) {
    e["thr_ma"] = r["thr_ma"];
  }
  e["ntc_c"] = r["ntc_c"];
}

JsonDocument load_index() {
  JsonDocument d;
  File f = LittleFS.open("/m/index.json", "r");
  if (!f || deserializeJson(d, f)) d.to<JsonArray>();
  return d;
}

void save_index(JsonDocument& d) {
  File f = LittleFS.open("/m/index.json", "w");
  if (f) serializeJson(d, f);
}
}  // namespace

void Store::begin() {
  if (!LittleFS.exists("/m")) LittleFS.mkdir("/m");
  Preferences p;
  p.begin("store", true);
  next_id_ = p.getUInt("next", 1);
  p.end();
  curve.reserve(16000);
}

void Store::start(const char* type, const String& meta_json) {
  // flash work here is safe: the Pico first measures the zero and the light state (at least 30 ms)
  prune();
  id_ = next_id_++;
  Preferences p;
  p.begin("store", false);
  p.putUInt("next", next_id_);
  p.end();
  buf_ = String();
  buf_.reserve(64 * 1024);
  buf_ += meta_json;
  buf_ += '\n';
  recording_ = true;
  JsonDocument meta;
  deserializeJson(meta, meta_json);
  mask_.set(meta["mask"]);
  curve.clear();
  last_type = type;
}

void Store::append(const char* line) {
  if (!recording_ || buf_.length() > MAX_BYTES) return;
  buf_ += line;
  buf_ += '\n';
}

void Store::finish(JsonDocument* result) {
  if (!recording_) return;
  recording_ = false;
  File f = LittleFS.open(path_of(id_), "w");  // the Pico is idle after "done"
  if (f) {
    f.write((const uint8_t*)buf_.c_str(), buf_.length());
    f.close();
  }
  buf_ = String();
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx = load_index();
  JsonArray a = idx.as<JsonArray>();
  JsonObject e = a.add<JsonObject>();
  e["id"] = id_;
  e["time"] = (uint32_t)time(nullptr);
  e["type"] = last_type;
  fill_entry(e, result ? result->as<JsonVariantConst>() : JsonVariantConst(), mask_.as<JsonVariantConst>());
  while (a.size() > MAX_ENTRIES) a.remove(0);
  save_index(idx);
}

bool Store::update_mask(uint32_t id, JsonVariantConst m, uint32_t ts_default) {
  std::lock_guard<std::mutex> l(mtx_);
  File f = LittleFS.open(path_of(id), "r");
  if (!f) return false;
  String out;
  out.reserve(f.size() + 1024);
  JsonDocument res;
  bool have_res = false;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    if (!line.length()) continue;
    if (line.startsWith("{\"ev\":\"meta\"")) {
      JsonDocument d;
      if (!deserializeJson(d, line)) {
        d["mask"] = m;
        line = "";
        serializeJson(d, line);
      }
    } else if (line.startsWith("{\"ev\":\"result\"")) {
      if (!deserializeJson(res, line)) {
        mask::evaluate(res, m, ts_default);
        line = "";
        serializeJson(res, line);
        have_res = true;
      }
    }
    out += line;
    out += '\n';
  }
  f.close();
  f = LittleFS.open(path_of(id), "w");
  if (!f) return false;
  f.write((const uint8_t*)out.c_str(), out.length());
  f.close();
  JsonDocument idx = load_index();
  for (JsonObject e : idx.as<JsonArray>()) {
    if ((e["id"] | 0u) != id) continue;
    fill_entry(e, have_res ? res.as<JsonVariantConst>() : JsonVariantConst(), m);
    break;
  }
  save_index(idx);
  return true;
}

String Store::index_json() {
  std::lock_guard<std::mutex> l(mtx_);
  File f = LittleFS.open("/m/index.json", "r");
  if (!f) return "[]";
  return f.readString();
}

bool Store::remove(uint32_t id) {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx = load_index();
  JsonArray a = idx.as<JsonArray>();
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i]["id"] == id) {
      a.remove(i);
      break;
    }
  }
  save_index(idx);
  return LittleFS.remove(path_of(id));
}

size_t Store::remove(const std::vector<uint32_t>& ids) {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx = load_index();
  JsonArray a = idx.as<JsonArray>();
  size_t n = 0;
  for (size_t i = a.size(); i-- > 0;) {
    const uint32_t id = a[i]["id"] | 0u;
    if (std::find(ids.begin(), ids.end(), id) != ids.end()) {
      a.remove(i);
      n++;
    }
  }
  save_index(idx);
  for (uint32_t id : ids) LittleFS.remove(path_of(id));
  return n;
}

void Store::add_curve(JsonVariantConst ev) {
  if (!ev["part"].isNull()) return;  // the opening of a combined test: the Nextion graph shows the darkening
  JsonArrayConst t = ev["t"], r = ev["r"];
  const char* c = ev["c"] | "";
  const size_t n = min(t.size(), r.size());
  for (size_t i = 0; i < n && curve.size() < 20000; i++)
    curve.push_back({t[i].as<int32_t>(), r[i].as<int32_t>(), c[i] ? c[i] : 'L'});
}

bool Store::load(uint32_t id, JsonDocument& result) {
  File f = LittleFS.open(path_of(id), "r");
  if (!f) return false;
  curve.clear();
  bool got = false;
  JsonDocument d;
  while (f.available()) {
    const String line = f.readStringUntil('\n');
    if (deserializeJson(d, line)) continue;
    const char* ev = d["ev"] | "";
    if (!strcmp(ev, "curve")) {
      add_curve(d);
    } else if (!strcmp(ev, "result")) {
      result.set(d);
      got = true;
    } else if (!strcmp(ev, "meta")) {
      last_type = (const char*)(d["type"] | "");
    }
  }
  return got;
}

// Delete the oldest measurements until there is room for a new one.
void Store::prune() {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx = load_index();
  JsonArray a = idx.as<JsonArray>();
  bool changed = false;
  while (a.size() && LittleFS.totalBytes() - LittleFS.usedBytes() < MIN_FREE) {
    LittleFS.remove(path_of(a[0]["id"] | 0));
    a.remove(0);
    changed = true;
  }
  if (changed) save_index(idx);
}
