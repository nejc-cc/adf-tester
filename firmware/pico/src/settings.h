#pragma once
#include <stdint.h>

enum class GainMode : uint8_t { Auto = 0, Hi = 1, Lo = 2 };
enum class BtnAction : uint8_t { Darken = 0, Open = 1, Threshold = 2, Cycle = 3 };

// Layouts stored by older firmware (V1: up to btn, V2: + settle_ms). Never change them: settings_load() reads
// old flash with them. New fields go into Config below, with a new MAGIC in settings.cpp.
struct ConfigV1 {
  uint16_t ir_ma = 150;     // IR current during the flash, 0..300 mA
  uint16_t mod_hz = 1000;   // IR flicker frequency, 0 = steady (hardware cuts steady IR after ~15 ms)
  uint8_t mod_duty = 50;    // flicker duty, %
  uint8_t reps = 1;         // darkening repetitions, 1..16
  bool ets = true;          // shift the trigger by 4 us / reps between repetitions
  uint16_t cap_ms = 120;    // darkening capture length, <= 120 ms
  uint16_t rf_sw_ms = 20;   // switch to Rf 27k after this time (only when starting at 2.7k), 0 = never
  GainMode gain = GainMode::Auto;
  uint16_t hold_ms = 300;   // opening test: time dark before IR off
  uint16_t open_ms = 1200;  // opening test: capture after IR off
  BtnAction btn = BtnAction::Darken;
};

struct ConfigV2 : ConfigV1 {
  // wait after the white LED turns on: its step can trigger the filter, which reopens after its delay (0.1-1 s)
  uint16_t settle_ms = 1500;
};

struct Config : ConfigV2 {
  // on-board LEDs (Pico, ESP32 RGB) dark while the sensor is in use: measurements and the live view.
  // A test whether they disturb the reading; it is stored with every measurement (meta cfg).
  bool leds_off = false;
};

struct Calib {
  bool valid = false;
  float iopen_na = 0;  // photocurrent with the white LED and no filter in the holder
};

extern Config cfg;
extern Calib cal;

void settings_load();
void settings_save();
void settings_clamp();
