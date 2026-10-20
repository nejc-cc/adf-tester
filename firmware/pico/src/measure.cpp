#include "measure.h"
#include <Arduino.h>
#include <math.h>
#include "analysis.h"
#include "capture.h"
#include "hardware/clocks.h"
#include "hw.h"
#include "proto.h"
#include "settings.h"

volatile bool abort_requested = false;

namespace {
constexpr uint32_t PRE_SAMPLES = 200;  // 400 us before the IR flash (100 SIG_LO samples)
constexpr uint8_t MAX_RUNS = 16;

struct Prep {
  Zero z;
  bool lo_range = false;
  float level = 0;  // light state, high-gain SIG_LO counts
  float code = 0;
  float ntc = NAN;
};

void cleanup() {
  ir_off();
  ir_set_ma(0);
  wled(false);
  gain_lo(false);
}

void progress(const char* what, int run, int of) {
  out::begin("progress");
  out::str("what", what);
  out::num("run", run);
  out::num("of", of);
  out::end();
}

// Zero (LED off) for both ranges, then light state and range selection.
bool prepare(Prep& p) {
  ir_off();
  wled(false);
  delay(5);
  for (int g = 0; g < 2; g++) {
    gain_lo(g == 1);
    delay(3);
    p.z.lo[g] = adc_avg(1, 128);
    p.z.hi[g] = adc_avg(2, 128);
  }
  if (p.z.hi[0] > 3000.0f) {
    out::error("ambient", "Svetloba okolice doseže senzor: zapri nosilec.");
    return false;
  }
  p.ntc = ntc_celsius();

  wled(true);
  delay(30);
  bool lo = cfg.gain == GainMode::Lo;
  if (cfg.gain == GainMode::Auto) {
    gain_lo(false);
    delay(2);
    lo = adc_avg(1, 64) > 3500.0f;
  }
  gain_lo(lo);
  delay(2);
  p.code = adc_avg(1, 64);
  p.lo_range = lo;
  if (p.code >= 3800.0f) {
    out::error("too_bright", "Preveč svetlobe: zmanjšaj tok bele LED (RV1).");
    return false;
  }
  if (p.code - p.z.lo[lo] < 30.0f) {
    out::error("too_dark", "Premalo svetlobe: preveri belo LED ali povečaj njen tok (RV1).");
    return false;
  }
  p.level = level_from_codes(p.code, p.z, lo);
  return true;
}

float current_level(const Prep& p) { return level_from_codes(adc_avg(1, 32), p.z, p.lo_range); }

// Wait until the filter is clear again (its delay setting is 0.1-1 s).
bool wait_reopen(const Prep& p, float ref, uint32_t timeout_ms) {
  const uint32_t t0 = millis();
  int ok = 0;
  while (millis() - t0 < timeout_ms) {
    poll_abort();
    if (abort_requested) return false;
    ok = current_level(p) >= 0.9f * ref ? ok + 1 : 0;
    if (ok >= 3) return true;
    delay(20);
  }
  return false;
}

void send_prep(const Prep& p) {
  out::fnum("ntc_c", p.ntc, 1);
  out::str("range", p.lo_range ? "2k7" : "27k");
  out::fnum("i_l_na", counts_to_na(p.level), 1);
}

struct Stat {
  float sum = 0, sum2 = 0;
  int n = 0;
  void add(float v) {
    if (!isfinite(v)) return;
    sum += v;
    sum2 += v * v;
    n++;
  }
  void print(const char* k, int dec) {
    out::key(k);
    out::raw("[");
    out::rawf(n ? sum / n : NAN, dec);
    out::raw(",");
    out::rawf(n > 1 ? sqrtf(fmaxf(0.0f, (sum2 - sum * sum / n) / (n - 1))) : NAN, dec);
    out::raw(",");
    out::rawi(n);
    out::raw("]");
  }
};

bool capture_and_stop(const CaptureSpec& spec, CaptureResult& res) {
  const bool ok = capture_run(spec, res);
  ir_off();
  return ok;
}
}  // namespace

void poll_abort() {
  JsonDocument doc;
  if (!proto_poll(doc)) return;
  const char* cmd = doc["cmd"] | "";
  if (!strcmp(cmd, "abort")) abort_requested = true;
  else out::error("busy", "Meritev poteka.");
}

void measure_light() {
  Prep p;
  const bool ok = prepare(p);
  if (ok) {
    out::begin("light");
    send_prep(p);
    out::fnum("code", p.code, 1);
    out::fnum("zero_lo", p.z.lo[p.lo_range], 1);
    out::fnum("zero_hi", p.z.hi[p.lo_range], 1);
    if (cal.valid) out::fnum("t_l", counts_to_na(p.level) / cal.iopen_na, 4);
    out::end();
  }
  cleanup();
}

void measure_calibrate() {
  Prep p;
  if (prepare(p)) {
    cal.iopen_na = counts_to_na(p.level);
    cal.valid = cal.iopen_na > 0;
    settings_save();
    out::begin("calibrated");
    send_prep(p);
    out::fnum("iopen_na", cal.iopen_na, 1);
    out::end();
  }
  cleanup();
}

void measure_darken() {
  abort_requested = false;
  out::begin("busy");
  out::str("what", "darken");
  out::end();
  Prep p;
  if (!prepare(p)) {
    cleanup();
    return;
  }
  ir_set_ma(cfg.ir_ma);
  delay(10);

  const uint8_t reps = cfg.reps;
  Analysis runs[MAX_RUNS];
  float phase_us[MAX_RUNS];
  bool range_switched = false;
  int done = 0;
  const float fsys = (float)clock_get_hz(clk_sys);
  for (uint8_t run = 0; run < reps; run++) {
    progress("darken", run + 1, reps);
    if (run > 0 && !wait_reopen(p, p.level, 5000)) {
      if (!abort_requested) out::error("no_reopen", "Maska se ni odprla v 5 s (preveri nastavitev zakasnitve).");
      break;
    }
    if (abort_requested) break;
    gain_lo(p.lo_range);
    delay(2);
    ir_prepare(cfg.mod_hz, cfg.mod_duty);

    CaptureSpec spec;
    spec.n = ((uint32_t)cfg.cap_ms * 500u) & ~1u;
    if (spec.n > CAP_MAX) spec.n = CAP_MAX;
    spec.sample_us = 2.0f;
    spec.trig_idx = PRE_SAMPLES;
    phase_us[run] = cfg.ets ? 4.0f * run / reps : 0.0f;
    spec.trig_delay_cycles = (uint32_t)lroundf(phase_us[run] * fsys * 1e-6f);
    spec.action = TrigAction::IrOn;
    spec.irq_off_until_trigger = true;
    if (p.lo_range && cfg.rf_sw_ms) {
      const uint32_t idx = PRE_SAMPLES + (uint32_t)cfg.rf_sw_ms * 500u;
      if (idx + 2000 < spec.n) spec.gain_hi_idx = idx & ~1u;
    }
    CaptureResult res;
    if (!capture_and_stop(spec, res)) {
      out::error("capture", "Zajem ni uspel.");
      break;
    }
    range_switched = res.gain_hi_idx != 0;
    gain_lo(p.lo_range);

    Analysis& a = runs[run];
    analyze_darken(res, p.z, a);
    curve_begin(run);
    emit_curve_darken(res, p.z, a, curve_point);
    curve_end();
    done++;
  }

  // result
  out::begin("result");
  out::str("type", "darken");
  send_prep(p);
  out::num("ir_ma", cfg.ir_ma);
  out::num("mod_hz", cfg.mod_hz);
  out::boolean("range_switch", range_switched);
  out::boolean("cal", cal.valid);
  Stat s_ts, s_t3, s_st, s_t10, s_od;
  out::key("runs");
  out::raw("[");
  for (int i = 0; i < done; i++) {
    const Analysis& a = runs[i];
    const float d_od = a.r_tail > 0 ? -log10f(a.r_tail) : NAN;
    s_ts.add(a.ts);
    s_t3.add(a.t3x);
    s_st.add(a.t_start);
    s_t10.add(a.t10);
    s_od.add(d_od);
    if (i) out::raw(",");
    out::raw("{");
    out::raw("\"run\":");
    out::rawi(i);
    out::raw(",\"phase_us\":");
    out::rawf(phase_us[i], 2);
    out::raw(",\"t_start\":");
    out::rawf(a.t_start, 2);
    out::raw(",\"t10\":");
    out::rawf(a.t10, 2);
    out::raw(",\"t3x\":");
    out::rawf(a.t3x, 2);
    out::raw(",\"ts\":");
    out::rawf(a.ts, 2);
    out::raw(",\"r_dark_ppb\":");
    out::rawi(isfinite(a.r_tail) ? (int32_t)lroundf(a.r_tail * 1e9f) : 0);
    out::raw(",\"d_od\":");
    out::rawf(d_od, 3);
    out::raw(",\"g_hl\":");
    out::rawf(a.g_hl, 2);
    out::raw(",\"k_rf\":");
    out::rawf(a.k_rf, 3);
    out::raw("}");
  }
  out::raw("]");
  out::key("stats");
  out::raw("{");
  out::raw("\"n\":");
  out::rawi(done);
  s_ts.print("ts", 2);
  s_t3.print("t3x", 2);
  s_st.print("t_start", 2);
  s_t10.print("t10", 2);
  s_od.print("d_od", 3);
  out::raw("}");
  if (cal.valid && p.level > 0) {
    const float din_l = 1.0f + 7.0f / 3.0f * log10f(cal.iopen_na / counts_to_na(p.level));
    out::fnum("din_l", din_l, 2);
    out::fnum("din_d", s_od.n ? din_l + 7.0f / 3.0f * (s_od.sum / s_od.n) : NAN, 2);
  }
  out::end();
  cleanup();
}

void measure_open() {
  abort_requested = false;
  out::begin("busy");
  out::str("what", "open");
  out::end();
  Prep p;
  if (!prepare(p)) {
    cleanup();
    return;
  }
  ir_set_ma(cfg.ir_ma);
  delay(10);
  const uint16_t hz = cfg.mod_hz ? cfg.mod_hz : 1000;  // steady IR is cut by hardware after ~15 ms
  ir_prepare(hz, cfg.mod_duty);
  ir_fire();

  const uint32_t pre_ms = 100;
  delay(cfg.hold_ms > pre_ms + 20 ? cfg.hold_ms - pre_ms : 20);
  CaptureSpec spec;
  spec.n = CAP_MAX;
  spec.sample_us = (float)(pre_ms + cfg.open_ms) * 1000.0f / (float)CAP_MAX;
  if (spec.sample_us < 2.0f) spec.sample_us = 2.0f;
  spec.trig_idx = ((uint32_t)(pre_ms * 1000.0f / spec.sample_us)) & ~1u;
  spec.action = TrigAction::IrOff;
  spec.irq_off_until_trigger = false;
  CaptureResult res;
  const bool ok = capture_and_stop(spec, res);
  wled(false);
  if (!ok) {
    out::error("capture", "Zajem ni uspel.");
    cleanup();
    return;
  }
  Analysis a;
  a.i_ref = p.level;
  analyze_open(res, p.z, a);
  curve_begin(0);
  emit_curve_uniform(res, p.z, a, 600, curve_point);
  curve_end();

  out::begin("result");
  out::str("type", "open");
  send_prep(p);
  out::num("ir_ma", cfg.ir_ma);
  out::num("mod_hz", hz);
  out::num("hold_ms", cfg.hold_ms);
  out::fnum("t_open_start", a.t_open_start, 1);
  out::fnum("t_open50", a.t_open50, 1);
  out::fnum("t_open90", a.t_open90, 1);
  out::num("r_dark_ppb", isfinite(a.r_pre) ? (int32_t)lroundf(a.r_pre * 1e9f) : 0);
  out::fnum("r_end", a.r_tail, 4);
  out::end();
  cleanup();
}

void measure_threshold() {
  abort_requested = false;
  out::begin("busy");
  out::str("what", "threshold");
  out::end();
  Prep p;
  if (!prepare(p)) {
    cleanup();
    return;
  }
  const uint16_t hz = cfg.mod_hz ? cfg.mod_hz : 1000;
  int step = 0;

  // one IR burst at `ma`: true if the filter darkened (r below 0.3)
  auto test = [&](float ma, bool& valid) -> bool {
    valid = false;
    ir_set_ma(ma);
    delay(8);
    gain_lo(p.lo_range);
    ir_prepare(hz, cfg.mod_duty);
    CaptureSpec spec;
    spec.n = 8000;
    spec.sample_us = 10.0f;  // 80 ms, IR on after 8 ms
    spec.trig_idx = 800;
    spec.action = TrigAction::IrOn;
    spec.irq_off_until_trigger = false;
    CaptureResult res;
    if (!capture_and_stop(spec, res)) return false;
    const float rmin = min_r_after_trigger(res, p.z, p.level, 2000.0f);
    const bool dark = isfinite(rmin) && rmin < 0.3f;
    out::begin("step");
    out::num("n", ++step);
    out::fnum("ma", ma, 2);
    out::boolean("dark", dark);
    out::fnum("rmin", rmin, 4);
    out::end();
    valid = true;
    if (dark) valid = wait_reopen(p, p.level, 5000);
    else delay(50);
    return dark;
  };

  bool valid = false;
  float lo = 1.0f, hi = cfg.ir_ma > 1 ? cfg.ir_ma : 300.0f;
  float thr = NAN;
  const char* note = "";
  if (!test(hi, valid)) {
    note = valid ? "Maska ne zatemni niti pri največjem toku." : "Meritev prekinjena.";
  } else if (!valid) {
    note = "Maska se ni odprla.";
  } else if (test(lo, valid)) {
    thr = lo;
    note = "Maska zatemni že pri najmanjšem toku.";
  } else {
    while (hi / lo > 1.05f && !abort_requested) {
      const float mid = sqrtf(lo * hi);
      const bool d = test(mid, valid);
      if (!valid && d) {
        note = "Maska se ni odprla.";
        break;
      }
      if (d) hi = mid;
      else lo = mid;
    }
    thr = hi;
  }
  out::begin("result");
  out::str("type", "threshold");
  send_prep(p);
  out::num("mod_hz", hz);
  out::fnum("thr_ma", thr, 2);
  out::str("note", note);
  out::end();
  cleanup();
}
