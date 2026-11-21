#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>
#include <mutex>
#include <vector>

// Measurements on LittleFS: /m/<id>.jsonl holds a meta line, the Pico's curve lines and its result line.
// /m/index.json keeps one summary per measurement for the history list.
struct CurvePoint {
  int32_t t10;  // tenths of us
  int32_t ppb;  // r * 1e9
  char ch;
};

class Store {
 public:
  void begin();
  void start(const char* type, const String& meta_json);  // on "busy"
  void append(const char* line);                          // curve / result / error lines
  void finish(JsonDocument* result);                      // on "done"
  bool recording() const { return recording_; }
  uint32_t current_id() const { return id_; }
  uint32_t next_id() const { return next_id_; }
  String index_json();
  bool remove(uint32_t id);
  size_t remove(const std::vector<uint32_t>& ids);  // several at once, one index rewrite; returns how many were found
  // new mask data for a stored measurement: rewrites its meta line, re-evaluates its result and the index entry
  bool update_mask(uint32_t id, JsonVariantConst mask, uint32_t ts_default);
  void add_curve(JsonVariantConst ev);               // points of one "curve" event into `curve` (darkening only)
  bool load(uint32_t id, JsonDocument& result);      // stored measurement back into `curve`, its result line

  // last measurement kept in RAM for the Nextion graph
  std::vector<CurvePoint> curve;
  String last_type;

 private:
  std::mutex mtx_;  // index.json is read from the web task
  // The lines of the running measurement stay in RAM (PSRAM) and go to flash on "done": while the flash is
  // written the UART interrupt cannot run, and at 921600 baud its 128-byte FIFO overflows in 1.4 ms.
  String buf_;
  bool recording_ = false;
  JsonDocument mask_;  // mask of the running measurement, for its index entry
  uint32_t id_ = 0;
  uint32_t next_id_ = 1;
  void prune();
};

extern Store store;
