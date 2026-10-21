#include "store.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <time.h>

Store store;

namespace {
constexpr size_t MIN_FREE = 200 * 1024;  // keep this much free for the next measurement
constexpr size_t MAX_ENTRIES = 200;

String path_of(uint32_t id) { return "/m/" + String(id) + ".jsonl"; }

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
  if (file_) file_.close();
  prune();
  id_ = next_id_++;
  Preferences p;
  p.begin("store", false);
  p.putUInt("next", next_id_);
  p.end();
  file_ = LittleFS.open(path_of(id_), "w");
  if (file_) {
    file_.print(meta_json);
    file_.print('\n');
  }
  curve.clear();
  last_type = type;
}

void Store::append(const char* line) {
  if (file_) {
    file_.print(line);
    file_.print('\n');
  }
}

void Store::finish(JsonDocument* result) {
  if (!file_) return;
  file_.close();
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx = load_index();
  JsonArray a = idx.as<JsonArray>();
  JsonObject e = a.add<JsonObject>();
  e["id"] = id_;
  e["time"] = (uint32_t)time(nullptr);
  e["type"] = last_type;
  if (result) {
    JsonDocument& r = *result;
    if (!strcmp(r["type"] | "", "darken")) {
      e["ts"] = r["stats"]["ts"][0];
      e["t3x"] = r["stats"]["t3x"][0];
      e["n"] = r["stats"]["n"];
      e["din_l"] = r["din_l"];
      e["din_d"] = r["din_d"];
      e["d_od"] = r["stats"]["d_od"][0];
    } else if (!strcmp(r["type"] | "", "open")) {
      e["t_open50"] = r["t_open50"];
      e["t_open90"] = r["t_open90"];
    } else if (!strcmp(r["type"] | "", "threshold")) {
      e["thr_ma"] = r["thr_ma"];
    }
    e["ntc_c"] = r["ntc_c"];
  }
  while (a.size() > MAX_ENTRIES) a.remove(0);
  save_index(idx);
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

void Store::add_curve(JsonVariantConst ev) {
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
