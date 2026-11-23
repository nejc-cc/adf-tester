#include "store.h"
#include <algorithm>
#include <LittleFS.h>
#include <SD.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include "mask.h"
#include "pins.h"
#include <Preferences.h>
#include <time.h>

Store store;

namespace {
// keep this much free for the next measurement (combined test ~180 KB, MAX_BYTES at most)
constexpr size_t MIN_FREE_FLASH = 200 * 1024;
constexpr uint64_t MIN_FREE_CARD = 4 * 1024 * 1024;
// entries in the history list; on the card the files of older ones stay (readable on a PC), on LittleFS the
// free space runs out long before (one 16-repetition darkening test is ~80 KB)
constexpr size_t MAX_ENTRIES_FLASH = 200;
constexpr size_t MAX_ENTRIES_CARD = 1000;  // index.json ~200 KB
constexpr size_t MAX_BYTES = 512 * 1024;   // one measurement in RAM (PSRAM); 16 slow repetitions are ~300 KB
constexpr uint32_t SD_HZ[] = {10000000, 4000000};  // hand-wired reader: the slower clock if the faster fails

SPIClass sd_spi(FSPI);
bool card = false;

fs::FS& mfs() { return card ? static_cast<fs::FS&>(SD) : static_cast<fs::FS&>(LittleFS); }

// The index of a full card is ~1000 objects: ArduinoJson's 1 KB pools would land in internal RAM
// (malloc puts only blocks over 4 KB in PSRAM), so index documents use PSRAM directly.
struct PsramAllocator : ArduinoJson::Allocator {
  void* allocate(size_t n) override {
    void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(n);
  }
  void deallocate(void* p) override { free(p); }
  void* reallocate(void* p, size_t n) override {
    void* q = heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return q ? q : realloc(p, n);
  }
};
PsramAllocator psram;

String path_of(uint32_t id) { return "/m/" + String(id) + ".jsonl"; }

// what the history lists: results, mask and verdict
void fill_entry(JsonObject e, JsonVariantConst r, JsonVariantConst m) {
  for (const char* k : {"mask", "sn", "owner", "din_src", "shade_set", "shade_ok", "ts_ok", "dark_over", "din_d_min",
                        "d_od_max"})
    e.remove(k);
  String name = String((const char*)(m["maker"] | "")) + " " + (const char*)(m["model"] | "");
  name.trim();
  if (name.length()) e["mask"] = name;
  if (m["sn"].is<const char*>()) e["sn"] = m["sn"];
  if (m["owner"].is<const char*>()) e["owner"] = m["owner"];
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
    if (r["dark_over"] | false) {  // dark state beyond the measuring range: din_d_min is a lower bound
      e["dark_over"] = true;
      e["d_od_max"] = r["d_od_max"];
      if (!r["din_d_min"].isNull()) e["din_d_min"] = r["din_d_min"];
    }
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

void load_index(fs::FS& fs, JsonDocument& d) {
  File f = fs.open("/m/index.json", "r");
  if (!f || deserializeJson(d, f)) d.to<JsonArray>();
}

bool save_index(fs::FS& fs, JsonDocument& d) {
  File f = fs.open("/m/index.json", "w");
  if (!f) return false;
  const size_t n = measureJson(d);
  const bool ok = serializeJson(d, f) == n;
  f.close();
  return ok;
}

void load_index(JsonDocument& d) { load_index(mfs(), d); }
bool save_index(JsonDocument& d) { return save_index(mfs(), d); }

bool copy_file(fs::FS& from, fs::FS& to, const String& path) {
  File in = from.open(path, "r");
  if (!in) return false;
  File out = to.open(path, "w");
  if (!out) return false;
  constexpr size_t CHUNK = 8192;
  uint8_t* buf = (uint8_t*)heap_caps_malloc(CHUNK, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) return false;
  size_t total = 0;
  bool ok = true;
  while (ok && in.available()) {
    const size_t n = in.read(buf, CHUNK);
    ok = n > 0 && out.write(buf, n) == n;
    total += n;
  }
  free(buf);
  out.close();
  return ok && total == in.size();
}

// Measurements on LittleFS (made without the card) move onto the card. Ids come from one counter in NVS,
// so the flash entries are newer than those on the card and are simply appended.
void migrate() {
  JsonDocument src(&psram), dst(&psram);
  load_index(LittleFS, src);
  JsonArray s = src.as<JsonArray>();
  if (!s.size()) return;
  load_index(SD, dst);
  JsonArray d = dst.as<JsonArray>();
  std::vector<uint32_t> moved;
  for (JsonObject e : s) {
    const uint32_t id = e["id"] | 0u;
    if (!copy_file(LittleFS, SD, path_of(id))) continue;
    d.add(e);
    moved.push_back(id);
  }
  while (d.size() > MAX_ENTRIES_CARD) d.remove(0);
  if (moved.empty() || !save_index(SD, dst)) return;  // the flash copies stay until the card takes them
  for (size_t i = s.size(); i-- > 0;) {
    const uint32_t id = s[i]["id"] | 0u;
    if (std::find(moved.begin(), moved.end(), id) == moved.end()) continue;
    LittleFS.remove(path_of(id));
    s.remove(i);
  }
  save_index(LittleFS, src);
  Serial.printf("store: %u measurements moved to the card\n", (unsigned)moved.size());
}

bool mount_card() {
  if (!sd_spi.begin(pin::SD_SCK, pin::SD_MISO, pin::SD_MOSI, pin::SD_CS)) return false;
  gpio_pullup_en((gpio_num_t)pin::SD_MISO);  // DO floats while the card is busy or absent
  for (uint32_t hz : SD_HZ) {
    if (SD.begin(pin::SD_CS, sd_spi, hz, "/sd", 8) && SD.cardType() != CARD_NONE) {
      Serial.printf("store: SD card %llu MB at %lu Hz\n", SD.cardSize() >> 20, (unsigned long)hz);
      return true;
    }
    SD.end();
  }
  sd_spi.end();
  return false;
}
}  // namespace

void Store::begin() {
  if (!LittleFS.exists("/m")) LittleFS.mkdir("/m");
  card = mount_card();
  if (card) {
    if (!SD.exists("/m")) SD.mkdir("/m");
    migrate();
    SD.usedBytes();  // FatFs caches the free-cluster count: later calls (prune at "busy") are quick
  }
  Preferences p;
  p.begin("store", true);
  next_id_ = p.getUInt("next", 1);
  p.end();
  curve.reserve(16000);
}

bool Store::on_card() const { return card; }
fs::FS& Store::files() { return mfs(); }
uint64_t Store::used_bytes() { return card ? SD.usedBytes() : LittleFS.usedBytes(); }
uint64_t Store::total_bytes() { return card ? SD.totalBytes() : LittleFS.totalBytes(); }
bool Store::copy(fs::FS& from, fs::FS& to, const String& path) { return copy_file(from, to, path); }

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

bool Store::finish(JsonDocument* result) {
  if (!recording_) return false;
  recording_ = false;
  File f = mfs().open(path_of(id_), "w");  // the Pico is idle after "done"
  bool ok = (bool)f;
  if (f) {
    ok = f.write((const uint8_t*)buf_.c_str(), buf_.length()) == buf_.length();
    f.close();
  }
  buf_ = String();
  if (!ok) {
    mfs().remove(path_of(id_));
    return false;
  }
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx(&psram);
  load_index(idx);
  JsonArray a = idx.as<JsonArray>();
  JsonObject e = a.add<JsonObject>();
  e["id"] = id_;
  e["time"] = (uint32_t)time(nullptr);
  e["type"] = last_type;
  fill_entry(e, result ? result->as<JsonVariantConst>() : JsonVariantConst(), mask_.as<JsonVariantConst>());
  while (a.size() > (card ? MAX_ENTRIES_CARD : MAX_ENTRIES_FLASH)) a.remove(0);
  return save_index(idx);
}

bool Store::update_mask(uint32_t id, JsonVariantConst m, uint32_t ts_default) {
  std::lock_guard<std::mutex> l(mtx_);
  File f = mfs().open(path_of(id), "r");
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
  f = mfs().open(path_of(id), "w");
  if (!f) return false;
  f.write((const uint8_t*)out.c_str(), out.length());
  f.close();
  JsonDocument idx(&psram);
  load_index(idx);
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
  File f = mfs().open("/m/index.json", "r");
  if (!f) return "[]";
  return f.readString();
}

void Store::recent(size_t n, JsonDocument& out) {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx(&psram);
  load_index(idx);
  JsonArrayConst a = idx.as<JsonArrayConst>();
  JsonArray o = out.to<JsonArray>();
  for (size_t i = a.size() > n ? a.size() - n : 0; i < a.size(); i++) o.add(a[i]);
}

String Store::owner_of(const String& sn) {
  if (!sn.length()) return String();
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx(&psram);
  load_index(idx);
  JsonArrayConst a = idx.as<JsonArrayConst>();
  for (size_t i = a.size(); i-- > 0;)
    if (sn == (const char*)(a[i]["sn"] | "") && a[i]["owner"].is<const char*>()) return (const char*)a[i]["owner"];
  return String();
}

bool Store::remove(uint32_t id) {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx(&psram);
  load_index(idx);
  JsonArray a = idx.as<JsonArray>();
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i]["id"] == id) {
      a.remove(i);
      break;
    }
  }
  save_index(idx);
  return mfs().remove(path_of(id));
}

size_t Store::remove(const std::vector<uint32_t>& ids) {
  std::lock_guard<std::mutex> l(mtx_);
  JsonDocument idx(&psram);
  load_index(idx);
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
  for (uint32_t id : ids) mfs().remove(path_of(id));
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
  File f = mfs().open(path_of(id), "r");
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
  const uint64_t min_free = card ? MIN_FREE_CARD : MIN_FREE_FLASH;
  if (total_bytes() - used_bytes() >= min_free) return;
  JsonDocument idx(&psram);
  load_index(idx);
  JsonArray a = idx.as<JsonArray>();
  bool changed = false;
  while (a.size() && total_bytes() - used_bytes() < min_free) {
    mfs().remove(path_of(a[0]["id"] | 0));
    a.remove(0);
    changed = true;
  }
  if (changed) save_index(idx);
}
