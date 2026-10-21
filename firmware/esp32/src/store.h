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
  bool recording() const { return (bool)file_; }
  uint32_t current_id() const { return id_; }
  uint32_t next_id() const { return next_id_; }
  String index_json();
  bool remove(uint32_t id);
  void add_curve(JsonVariantConst ev);               // points of one "curve" event into `curve`
  bool load(uint32_t id, JsonDocument& result);      // stored measurement back into `curve`, its result line

  // last measurement kept in RAM for the Nextion graph
  std::vector<CurvePoint> curve;
  String last_type;

 private:
  std::mutex mtx_;  // index.json is read from the web task
  File file_;
  uint32_t id_ = 0;
  uint32_t next_id_ = 1;
  void prune();
};

extern Store store;
