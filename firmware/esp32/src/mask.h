#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// The filter under test. "current" is copied into the meta line of every new measurement:
//   {"maker","model","art","sn","owner","din_light","shade_set","ts_max_us","note"} (owner = customer)
// din_light = known light state (anchors the DIN scale), shade_set = shade set on the filter during the test,
// ts_max_us = switching-time limit. Saved profiles hold the data per model (see mask_profiles.h).
namespace mask {
void begin();  // after LittleFS
void loop();   // writes changes to flash, never while a measurement runs (the UART would lose data)

void current(JsonDocument& out);
bool set_current(JsonVariantConst in);
void profiles(JsonDocument& out);
bool save_profile(JsonVariantConst in);
bool delete_profile(const char* maker, const char* model);
void sanitize(JsonVariantConst in, JsonDocument& out);  // a mask object as stored with a measurement
uint32_t version();  // changes whenever the current mask or a profile changes (the Nextion page refreshes on it)

// Mask-dependent part of a darkening result, recomputed whenever the mask data change:
// - with a known light state: din_l / din_d from it and the measured ΔDIN (the Pico's calibration values move to
//   din_l_cal / din_d_cal), din_src = "known"; otherwise din_src = "cal" when the Pico calibrated
// - dark state below the measuring range (fewer than ~10 SIG_HI counts above the zero): dark_over = true,
//   d_od_max = the ΔOD that would still give those counts, din_d_min = din_l + 7/3 * d_od_max; no shade_ok then
// - "eval": shade_set + shade_ok (|din_d - set| <= 0.5, the EN 169 / EN 379 band), ts_max + ts_ok
// ts_default: limit when the mask has none (Nextion setting), 0 = none.
void evaluate(JsonDocument& result, JsonVariantConst m, uint32_t ts_default);
}  // namespace mask
