#include "settings.h"
#include <Arduino.h>
#include <EEPROM.h>

Config cfg;
Calib cal;

namespace {
constexpr uint32_t MAGIC = 0xADF70003;     // v3: Config.leds_off
constexpr uint32_t MAGIC_V2 = 0xADF70002;  // older layouts: read once and converted, keep the settings and the calibration
constexpr uint32_t MAGIC_V1 = 0xADF70001;
struct Stored {
  uint32_t magic;
  Config cfg;
  Calib cal;
};
struct StoredV2 {
  uint32_t magic;
  ConfigV2 cfg;
  Calib cal;
};
struct StoredV1 {
  uint32_t magic;
  ConfigV1 cfg;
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
  if (cfg.settle_ms > 5000) cfg.settle_ms = 5000;
  if ((uint8_t)cfg.btn > (uint8_t)BtnAction::Cycle) cfg.btn = BtnAction::Darken;
}

void settings_load() {
  EEPROM.begin(sizeof(Stored) + 16);
  Stored s;
  EEPROM.get(0, s);
  if (s.magic == MAGIC) {
    cfg = s.cfg;
    cal = s.cal;
  } else if (s.magic == MAGIC_V2) {
    StoredV2 s2;
    EEPROM.get(0, s2);
    static_cast<ConfigV2&>(cfg) = s2.cfg;
    cal = s2.cal;
    settings_clamp();
    settings_save();
  } else if (s.magic == MAGIC_V1) {
    StoredV1 s1;
    EEPROM.get(0, s1);
    static_cast<ConfigV1&>(cfg) = s1.cfg;
    cal = s1.cal;
    settings_clamp();
    settings_save();
  }
  settings_clamp();
}

void settings_save() {
  Stored s{MAGIC, cfg, cal};
  EEPROM.put(0, s);
  EEPROM.commit();
}
