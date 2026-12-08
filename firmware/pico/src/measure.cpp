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
  abort_requested = false;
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
    out::error("ambient", "Svetloba okolice doseže senzor: nos in cevko prisloni na leči maske ali pokrij s črno krpo.");
    return false;
  }
  p.ntc = ntc_celsius();

  wled(true);
  // The step of the white LED can trigger the filter when its sensors see the LED (on the bench). Steady light
  // does not hold it dark, so it reopens after its delay setting (0.1-1 s): wait before measuring the light state.
  const uint32_t t0 = millis();
  while (millis() - t0 < 30u + cfg.settle_ms) {
    poll_abort();
    if (abort_requested) return false;
    delay(10);
  }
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
    out::error("too_dark", "Premalo svetlobe: maska je morda še zatemnjena (podaljšaj čakanje po vklopu LED) "
                           "ali bela LED premalo sveti (RV1).");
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
  // periodic polls and START bookkeeping (the ESP32 sends btn_ext again when idle): no answer
  else if (strcmp(cmd, "status") && strcmp(cmd, "ping") && strcmp(cmd, "button_ack") && strcmp(cmd, "btn_ext"))
    out::error("busy", "Meritev poteka.");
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
    a.ir_period_us = ir_period_us();
    a.ir_on_us = ir_on_us();
    analyze_darken(res, p.z, a);
    curve_begin(run);
    emit_curve_darken(res, p.z, a, curve_point);
    curve_end();
    done++;
  }

  // runs where the filter did not darken have no times; they also stay out of the dark state (d_od)
  int n_dark = 0;
  for (int i = 0; i < done; i++)
    if (isfinite(runs[i].t3x)) n_dark++;
  if (done && !n_dark) out::error("no_dark", "Maska ni zatemnila: usmeri IR LED v njene senzorje ali povečaj tok IR.");
  else if (n_dark < done) out::error("no_dark_some", "Maska ni zatemnila v vseh ponovitvah; upoštevane so tiste, kjer je.");

  // result
  out::begin("result");
  out::str("type", "darken");
  out::num("n_dark", n_dark);
  send_prep(p);
  out::num("ir_ma", cfg.ir_ma);
  out::num("mod_hz", cfg.mod_hz);
  out::boolean("range_switch", range_switched);
  out::boolean("cal", cal.valid);
  Stat s_ts, s_t3, s_st, s_t10, s_od, s_ir;
  out::key("runs");
  out::raw("[");
  for (int i = 0; i < done; i++) {
    const Analysis& a = runs[i];
    const float d_od = a.r_tail > 0 ? -log10f(a.r_tail) : NAN;
    s_ts.add(a.ts);
    s_t3.add(a.t3x);
    s_st.add(a.t_start);
    s_t10.add(a.t10);
    s_ir.add(a.ir_add);
    if (isfinite(a.t3x)) s_od.add(d_od);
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
    out::raw(",\"ir_add\":");
    out::rawf(a.ir_add, 6);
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
  s_ir.print("ir_add", 6);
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

// Darkening and opening in every repetition: IR on (darkening capture as measure_darken), the IR stays on until
// hold_ms after it went on, IR off (opening capture as measure_open), then the next repetition once the filter is
// clear again. Steady IR (mod_hz 0) is cut by hardware after ~15 ms, so this test flickers at 1 kHz then.
void measure_cycle() {
  abort_requested = false;
  out::begin("busy");
  out::str("what", "cycle");
  out::end();
  Prep p;
  if (!prepare(p)) {
    cleanup();
    return;
  }
  ir_set_ma(cfg.ir_ma);
  delay(10);
  const uint16_t hz = cfg.mod_hz ? cfg.mod_hz : 1000;
  constexpr uint32_t PRE_OPEN_MS = 100;  // lead-in of the opening capture, the filter still held dark
  constexpr float OPENED_R = 0.3f;       // r above this while the IR holds the filter: it opened (as NOT_DARK_R)

  const uint8_t reps = cfg.reps;
  Analysis dk[MAX_RUNS], op[MAX_RUNS];
  float phase_us[MAX_RUNS], hold_max[MAX_RUNS];
  uint32_t hold_ms[MAX_RUNS];
  bool range_switched = false;
  int done = 0;
  const float fsys = (float)clock_get_hz(clk_sys);
  for (uint8_t run = 0; run < reps; run++) {
    progress("cycle", run + 1, reps);
    if (run > 0 && !wait_reopen(p, p.level, 5000)) {
      if (!abort_requested) out::error("no_reopen", "Maska se ni odprla v 5 s (preveri nastavitev zakasnitve).");
      break;
    }
    if (abort_requested) break;
    gain_lo(p.lo_range);
    delay(2);
    ir_prepare(hz, cfg.mod_duty);

    // darkening: the same capture as measure_darken, but the IR stays on afterwards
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
    const uint32_t t_on = millis();
    if (!capture_run(spec, res)) {
      ir_off();
      out::error("capture", "Zajem ni uspel.");
      break;
    }
    range_switched = range_switched || res.gain_hi_idx != 0;
    gain_lo(p.lo_range);
    Analysis& a = dk[run];
    a.ir_period_us = ir_period_us();
    a.ir_on_us = ir_on_us();
    analyze_darken(res, p.z, a);
    // opened again while the IR was still on: from 1 ms after 3x dark to the end of the capture
    const float mx_dark = isfinite(a.t3x) ? max_r_window(res, p.z, a.i_ref, 1000.0f, a.t3x + 1000.0f, 1e9f) : NAN;
    curve_begin(run);
    emit_curve_darken(res, p.z, a, curve_point);
    curve_end();

    // hold: the IR keeps flickering until hold_ms after it went on (the opening capture's lead-in included)
    while (millis() - t_on + PRE_OPEN_MS < cfg.hold_ms && !abort_requested) {
      poll_abort();
      delay(2);
    }
    if (abort_requested) {
      ir_off();
      break;
    }

    // opening: as measure_open, IR off at the trigger
    CaptureSpec os;
    os.n = CAP_MAX;
    os.sample_us = (float)(PRE_OPEN_MS + cfg.open_ms) * 1000.0f / (float)CAP_MAX;
    if (os.sample_us < 2.0f) os.sample_us = 2.0f;
    os.trig_idx = ((uint32_t)(PRE_OPEN_MS * 1000.0f / os.sample_us)) & ~1u;
    os.action = TrigAction::IrOff;
    os.irq_off_until_trigger = false;
    CaptureResult ores;
    hold_ms[run] = millis() - t_on + PRE_OPEN_MS;
    if (!capture_and_stop(os, ores)) {
      out::error("capture", "Zajem ni uspel.");
      break;
    }
    Analysis& o = op[run];
    o.i_ref = a.i_ref > 0 ? a.i_ref : p.level;  // this repetition's light state
    analyze_open(ores, p.z, o);
    const float mx_hold = max_r_window(ores, p.z, o.i_ref, 1000.0f, -1e9f, -1000.0f);
    hold_max[run] = fmaxf(isfinite(mx_dark) ? mx_dark : 0.0f, isfinite(mx_hold) ? mx_hold : 0.0f);
    curve_begin(run, "open");
    emit_curve_uniform(ores, p.z, o, 300, curve_point);
    curve_end();
    done++;
  }
  ir_off();

  int n_dark = 0, n_opened = 0, n_open = 0;
  for (int i = 0; i < done; i++) {
    if (!isfinite(dk[i].t3x)) continue;
    n_dark++;
    if (hold_max[i] > OPENED_R) n_opened++;
    if (isfinite(op[i].t_open90)) n_open++;
  }
  char msg[120];
  if (done && !n_dark) out::error("no_dark", "Maska ni zatemnila: usmeri IR LED v njene senzorje ali povečaj tok IR.");
  else if (n_dark < done) out::error("no_dark_some", "Maska ni zatemnila v vseh ponovitvah; upoštevane so tiste, kjer je.");
  if (n_opened) {
    snprintf(msg, sizeof msg, "Maska se je med držanjem odprla v %d od %d ponovitev.", n_opened, n_dark);
    out::error("hold_open", msg);
  }
  if (n_dark && n_open < n_dark) {
    snprintf(msg, sizeof msg, "Maska se ni odprla v času zajema v %d od %d ponovitev (podaljšaj zajem po izklopu IR).",
             n_dark - n_open, n_dark);
    out::error("no_open_some", msg);
  }

  out::begin("result");
  out::str("type", "cycle");
  out::num("n_dark", n_dark);
  send_prep(p);
  out::num("ir_ma", cfg.ir_ma);
  out::num("mod_hz", hz);
  out::num("open_ms", cfg.open_ms);
  out::boolean("range_switch", range_switched);
  out::boolean("cal", cal.valid);
  Stat s_ts, s_t3, s_st, s_t10, s_od, s_os, s_o50, s_o90, s_hold, s_ir;
  out::key("runs");
  out::raw("[");
  for (int i = 0; i < done; i++) {
    const Analysis& a = dk[i];
    const Analysis& o = op[i];
    const bool dark = isfinite(a.t3x);
    const float d_od = a.r_tail > 0 ? -log10f(a.r_tail) : NAN;
    s_ts.add(a.ts);
    s_t3.add(a.t3x);
    s_st.add(a.t_start);
    s_t10.add(a.t10);
    s_hold.add((float)hold_ms[i]);
    s_ir.add(a.ir_add);
    if (dark) {
      s_od.add(d_od);
      s_os.add(o.t_open_start);
      s_o50.add(o.t_open50);
      s_o90.add(o.t_open90);
    }
    if (i) out::raw(",");
    out::raw("{\"run\":");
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
    out::raw(",\"d_od\":");
    out::rawf(d_od, 3);
    out::raw(",\"ir_add\":");
    out::rawf(a.ir_add, 6);
    out::raw(",\"hold_ms\":");
    out::rawi((int32_t)hold_ms[i]);
    out::raw(",\"r_hold_max\":");
    out::rawf(dark ? hold_max[i] : NAN, 4);
    out::raw(",\"t_open_start\":");
    out::rawf(dark ? o.t_open_start : NAN, 1);
    out::raw(",\"t_open50\":");
    out::rawf(dark ? o.t_open50 : NAN, 1);
    out::raw(",\"t_open90\":");
    out::rawf(dark ? o.t_open90 : NAN, 1);
    out::raw("}");
  }
  out::raw("]");
  out::key("stats");
  out::raw("{\"n\":");
  out::rawi(done);
  out::raw(",\"n_opened\":");
  out::rawi(n_opened);
  s_ts.print("ts", 2);
  s_t3.print("t3x", 2);
  s_st.print("t_start", 2);
  s_t10.print("t10", 2);
  s_od.print("d_od", 3);
  s_os.print("t_open_start", 1);
  s_o50.print("t_open50", 1);
  s_o90.print("t_open90", 1);
  s_hold.print("hold_ms", 0);
  s_ir.print("ir_add", 6);
  out::raw("}");
  if (cal.valid && p.level > 0) {
    const float din_l = 1.0f + 7.0f / 3.0f * log10f(cal.iopen_na / counts_to_na(p.level));
    out::fnum("din_l", din_l, 2);
    out::fnum("din_d", s_od.n ? din_l + 7.0f / 3.0f * (s_od.sum / s_od.n) : NAN, 2);
  }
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

// ---------------------------------------------------------------- live view
namespace {
constexpr uint32_t LIVE_PERIOD_MS = 50;
constexpr uint32_t LIVE_TIMEOUT_MS = 60000;  // the web page renews it; a closed page must not leave the LED on
constexpr float LIVE_SAT = 3900.0f;
constexpr float VBIAS_NOM = 0.097f / afe::VREF * 4096.0f;  // ~132 codes, until it is measured

struct Live {
  bool on = false;
  bool wled = false;
  GainMode gain = GainMode::Auto;
  bool lo = false;       // range in use: true = Rf 2.7k
  bool flashed = false;  // an IR flash since the last report
  uint32_t next = 0;
  uint32_t alive = 0;
  float vb = VBIAS_NOM;  // VBIAS in ADC codes
  bool vb_ok = false;
} lv;

void live_range(bool lo) {
  lv.lo = lo;
  gain_lo(lo);
}

// One short IR burst with the measurement settings: enough to trigger the filter, shorter than a measurement.
void live_flash() {
  ir_set_ma(cfg.ir_ma);
  delay(10);
  ir_prepare(cfg.mod_hz, cfg.mod_duty);
  ir_fire();
  delay(20);
  ir_off();
  ir_set_ma(0);
  lv.flashed = true;
  lv.next = millis();  // report the darkened filter right away
}
}  // namespace

bool live_active() { return lv.on; }

void live_stop(const char* why) {
  if (!lv.on) return;
  lv.on = false;
  ir_off();
  ir_set_ma(0);
  wled(false);
  gain_lo(false);
  out::begin("live_end");
  out::str("why", why);
  out::end();
}

void live_cmd(bool has_wled, bool wled_on, const char* gain, bool flash, bool stop) {
  if (stop) return live_stop("stop");
  if (!lv.on) {
    lv = Live();
    lv.on = true;
    lv.next = millis();
    wled(false);
    live_range(false);
  }
  lv.alive = millis();
  if (has_wled) {
    lv.wled = wled_on;
    wled(wled_on);
  }
  if (gain && *gain) {
    lv.gain = !strcmp(gain, "hi") ? GainMode::Hi : !strcmp(gain, "lo") ? GainMode::Lo : GainMode::Auto;
    if (lv.gain != GainMode::Auto) live_range(lv.gain == GainMode::Lo);
  }
  if (flash) live_flash();
}

void live_tick() {
  if (!lv.on) return;
  const uint32_t now = millis();
  if (now - lv.alive > LIVE_TIMEOUT_MS) return live_stop("timeout");
  if ((int32_t)(now - lv.next) < 0) return;
  lv.next = now + LIVE_PERIOD_MS;
  // 20 short averages spread over ~10 ms, one period of the 100 Hz flicker of room lights
  float lo = 0, hi = 0;
  for (int i = 0; i < 20; i++) {
    lo += adc_avg(1, 8);
    hi += adc_avg(2, 8);
    delayMicroseconds(440);
  }
  lo /= 20.0f;
  hi /= 20.0f;
  const bool range_lo = lv.lo;
  // Both channels sit on VBIAS: SIG_HI = VB + 101 (SIG_LO - VB). While SIG_HI is in range that gives
  // VB = (101 SIG_LO - SIG_HI) / 100, tracked slowly; light does not change it.
  if (lo > 60.0f && hi > 60.0f && hi < 3800.0f) {  // both off the rails (~20 codes at the bottom)
    const float vb = (afe::G_HL * lo - hi) / (afe::G_HL - 1.0f);
    lv.vb = lv.vb_ok ? lv.vb + 0.1f * (vb - lv.vb) : vb;
    lv.vb_ok = true;
  }
  // in high-gain SIG_LO counts like the measurements; SIG_HI has 101x the resolution while it is in range.
  // Ambient light and dark current stay in: the web page tares them.
  const float v = (hi < LIVE_SAT ? (hi - lv.vb) / afe::G_HL : lo - lv.vb) * (range_lo ? afe::K_RF : 1.0f);
  out::begin("live");
  out::num("ms", (int32_t)now);
  out::fnum("lo", lo, 1);
  out::fnum("hi", hi, 1);
  out::fnum("vb", lv.vb, 1);
  out::str("range", range_lo ? "2k7" : "27k");
  out::fnum("i_na", counts_to_na(v), 3);
  out::boolean("sat", lo >= LIVE_SAT);
  out::boolean("wled", lv.wled);
  if (lv.flashed) out::boolean("flash", true);
  out::end();
  lv.flashed = false;
  if (lv.gain == GainMode::Auto) {  // with hysteresis: 3500 in 27k is ~340 in 2.7k
    if (!range_lo && lo > 3500.0f) live_range(true);
    else if (range_lo && lo - lv.vb < 250.0f) live_range(false);
  }
}
