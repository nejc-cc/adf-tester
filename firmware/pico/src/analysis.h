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
  float r_pre = NAN;    // mean r before the trigger
  float r_tail = NAN;   // mean r over the last quarter of the capture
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

// Curve for transfer: full resolution around the transition, binned elsewhere.
void emit_curve_darken(const CaptureResult& c, const Zero& z, const Analysis& a, PointSink sink);
void emit_curve_uniform(const CaptureResult& c, const Zero& z, const Analysis& a, uint32_t bins, PointSink sink);

float counts_to_na(float v);  // high-gain SIG_LO counts -> nA
float level_from_codes(float code_lo, const Zero& z, bool lo_range);  // slow light reading -> counts
