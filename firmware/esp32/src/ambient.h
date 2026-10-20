#pragma once
#include <Arduino.h>

// Ambient sensor on J9 (Qwiic): SHT4x (0x44, temperature + humidity) or TMP117 (0x48, temperature).
class Ambient {
 public:
  void begin();
  void loop();  // reads every 2 s
  float celsius() const { return c_; }
  float humidity() const { return rh_; }  // NAN for TMP117
  const char* sensor() const { return name_; }

 private:
  enum class Kind { None, Sht4x, Tmp117 } kind_ = Kind::None;
  const char* name_ = "";
  float c_ = NAN, rh_ = NAN;
  uint32_t next_ = 0;
  bool read_sht();
  bool read_tmp();
  void detect();
};

extern Ambient ambient;
