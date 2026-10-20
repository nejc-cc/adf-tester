#include "settings.h"
#include <Arduino.h>
#include <EEPROM.h>

Config cfg;
Calib cal;

namespace {
constexpr uint32_t MAGIC = 0xADF70001;
struct Stored {
  uint32_t magic;
  Config cfg;
  Calib cal;
};
}  // namespace

void settings_clamp() {
  if (cfg.ir_ma > 300) cfg.ir_ma = 300;
  if (cfg.mod_hz > 20000) cfg.mod_hz = 20000;
  if (cfg.mod_hz != 0 && cfg.mod_hz < 10) cfg.mod_hz = 10;
  if (cfg.mod_duty < 5) cfg.mod_duty = 5;
  if (cfg.mod_duty > 95) cfg.mod_duty = 95;
  if (cfg.reps < 1) cfg.reps = 1;
  if (cfg.reps > 16) cfg.reps = 16;
  if (cfg.cap_ms < 5) cfg.cap_ms = 5;
  if (cfg.cap_ms > 120) cfg.cap_ms = 120;
  if (cfg.rf_sw_ms >= cfg.cap_ms) cfg.rf_sw_ms = 0;
  if (cfg.hold_ms < 50) cfg.hold_ms = 50;
  if (cfg.hold_ms > 5000) cfg.hold_ms = 5000;
  if (cfg.open_ms < 100) cfg.open_ms = 100;
  if (cfg.open_ms > 3000) cfg.open_ms = 3000;
}

void settings_load() {
  EEPROM.begin(sizeof(Stored) + 16);
  Stored s;
  EEPROM.get(0, s);
  if (s.magic == MAGIC) {
    cfg = s.cfg;
    cal = s.cal;
  }
  settings_clamp();
}

void settings_save() {
  Stored s{MAGIC, cfg, cal};
  EEPROM.put(0, s);
  EEPROM.commit();
}
