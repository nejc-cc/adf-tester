#pragma once
#include <math.h>
#include <stdint.h>
#include "capture.h"

// ADC codes with the white LED off, per range: [0] = Rf 27k, [1] = Rf 2.7k
struct Zero {
  float lo[2] = {0, 0};
  float hi[2] = {0, 0};
};

// Signal values are expressed in "high-gain SIG_LO counts" (Rf 27k, x1), so both channels and both
// ranges share one scale. r = value / reference (light state = 1).
struct Analysis {
  float g_hl = 101.0f;  // SIG_HI / SIG_LO used for this capture
  float k_rf = 10.0f;   // Rf ratio used for this capture
  float i_ref = 0;      // reference level (light state)
  float r_pre = NAN;    // mean r before the trigger (opening: dark state before IR off, lower quartile)
  float r_tail = NAN;   // mean r over the last quarter of the capture (darkening with flicker: IR-off phases only)
  // IR schedule of a darkening capture, set by the caller from ir_period_us() / ir_on_us(): flicker period
  // (0 = steady) and on-time from IR on. IR light that reaches the sensor past the filter adds ir_add (relative to
  // the light state) while the IR is on; the analysis measures it and takes it off.
  float ir_period_us = 0;
  float ir_on_us = 10000.0f;
  float ir_add = 0;
  float ir_inv = 0;  // 1 / ir_period_us, set by analyze_darken
  float t_end = 0;      // time of the last point, us
  // darkening (t = 0 at IR on)
  float t_start = NAN, t10 = NAN, t3x = NAN, ts = NAN;
  // opening (t = 0 at IR off)
  float t_open_start = NAN, t_open50 = NAN, t_open90 = NAN;
};

using PointSink = void (*)(float t_us, float r, char ch);

// Darkening: reference = mean before the trigger.
void analyze_darken(const CaptureResult& c, const Zero& z, Analysis& a);
// Opening: reference = light level measured before the IR was switched on (i_ref already set in a).
void analyze_open(const CaptureResult& c, const Zero& z, Analysis& a);
// Threshold test: lowest r after the trigger, averaged over windows of avg_us.
float min_r_after_trigger(const CaptureResult& c, const Zero& z, float i_ref, float avg_us);
// Highest r in the window [t_from, t_to) (us from the trigger), averaged over windows of avg_us.
float max_r_window(const CaptureResult& c, const Zero& z, float i_ref, float avg_us, float t_from, float t_to);

// Curve for transfer: full resolution around the transition, binned elsewhere.
void emit_curve_darken(const CaptureResult& c, const Zero& z, const Analysis& a, PointSink sink);
void emit_curve_uniform(const CaptureResult& c, const Zero& z, const Analysis& a, uint32_t bins, PointSink sink);

float counts_to_na(float v);  // high-gain SIG_LO counts -> nA
float level_from_codes(float code_lo, const Zero& z, bool lo_range);  // slow light reading -> counts
