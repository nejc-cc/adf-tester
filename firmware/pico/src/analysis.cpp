#include "analysis.h"
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include "pins.h"

namespace {
constexpr uint16_t SAT = 3900;    // codes above this count as saturated (SIG_HI rails at 3.28 V > VREF)
constexpr float BLANK_US = 8.0f;  // ignore samples right after the range switch (TMUX charge injection)
constexpr float NOT_DARK_R = 0.3f;  // dark state above this (less than ~1.2 DIN darker): the filter did not darken
constexpr float IR_GUARD_US = 30.0f;  // the IR light reaches 90 % at the sensor ~13 us after an edge

// The IR schedule along one pass over a capture (t grows point by point): the start of the current flicker period
// is carried along, so a point costs a few additions instead of a division (the Pico has no FPU).
struct IrTrack {
  enum State : uint8_t { OFF, ON, EDGE_ON, EDGE_OFF };  // EDGE_*: within IR_GUARD_US after a flicker edge
  const Analysis& a;
  float p0 = 0;  // start of the flicker period that holds the last t

  State at(float t) {
    if (t < 0) return OFF;
    if (a.ir_period_us <= 0) return t < a.ir_on_us ? ON : OFF;
    if (t < p0) p0 = floorf(t * a.ir_inv) * a.ir_period_us;  // only if a pass goes back
    while (t >= p0 + a.ir_period_us) p0 += a.ir_period_us;
    const float ph = t - p0;
    if (ph < a.ir_on_us) return (ph < IR_GUARD_US && t >= IR_GUARD_US) ? EDGE_ON : ON;  // not the first edge at 0
    return ph < a.ir_on_us + IR_GUARD_US ? EDGE_OFF : OFF;
  }
  // Right after a flicker edge the IR light is still rising or falling at the sensor, so taking off ir_add there
  // would leave a dip (or a bump): those points are left out of crossings, the integral and the curve.
  static bool edge(State s) { return s == EDGE_ON || s == EDGE_OFF; }
  // r with the IR light taken off while the IR is on
  float r(float t, float v, State s) const { return v / a.i_ref - ((s == ON || s == EDGE_ON) ? a.ir_add : 0.0f); }
};

// Walks the capture pair by pair (SIG_LO, SIG_HI) and yields one point per pair:
// SIG_HI when it is in range (better resolution), otherwise SIG_LO.
struct PointGen {
  const CaptureResult& c;
  const Zero& z;
  float g_hl;
  float k_rf;

  bool range_lo(uint32_t i) const { return c.start_lo && !(c.gain_hi_idx && i >= c.gain_hi_idx); }
  bool blank(uint32_t i) const {
    return c.gain_hi_idx && i >= c.gain_hi_idx && (float)(i - c.gain_hi_idx) * c.sample_us < BLANK_US;
  }
  float t_of(uint32_t i) const { return ((float)i - (float)c.trig_idx) * c.sample_us - c.trig_offset_us; }

  // fn(t_us, value, ch) returns false to stop
  template <typename F>
  void run(F fn, uint32_t k_from = 0, uint32_t k_to = 0xFFFFFFFF) const {
    const uint32_t pairs = c.n / 2;
    if (k_to > pairs) k_to = pairs;
    uint16_t prev_hi = k_from > 0 ? (cap_buf[2 * k_from - 1] & 0x0FFF) : 4095;
    for (uint32_t k = k_from; k < k_to; k++) {
      const uint32_t il = 2 * k, ih = il + 1;
      const uint16_t lo = cap_buf[il] & 0x0FFF, hi = cap_buf[ih] & 0x0FFF;
      const bool bl = blank(il), bh = blank(ih);
      const bool hi_ok = hi < SAT && prev_hi < SAT && !bh;
      prev_hi = bh ? 4095 : hi;
      if (hi_ok) {
        const bool rl = range_lo(ih);
        const float v = ((float)hi - z.hi[rl]) / g_hl * (rl ? k_rf : 1.0f);
        if (!fn(t_of(ih) - (rl ? afe::DELAY_HI_LO_GAIN : afe::DELAY_HI_HI_GAIN), v, 'H')) return;
      } else if (lo < SAT && !bl) {
        const bool rl = range_lo(il);
        const float v = ((float)lo - z.lo[rl]) * (rl ? k_rf : 1.0f);
        if (!fn(t_of(il) - (rl ? afe::DELAY_LO_LO_GAIN : afe::DELAY_LO_HI_GAIN), v, 'L')) return;
      }
    }
  }
};

// SIG_HI / SIG_LO from steady samples where both channels are usable; nominal value otherwise.
float estimate_g_hl(const CaptureResult& c, const Zero& z) {
  float sum = 0;
  uint32_t n = 0;
  const uint32_t pairs = c.n / 2;
  for (uint32_t k = 1; k + 1 < pairs; k++) {
    const uint32_t il = 2 * k;
    const uint16_t lo = cap_buf[il] & 0x0FFF, hi = cap_buf[il + 1] & 0x0FFF;
    const uint16_t lo_prev = cap_buf[il - 2] & 0x0FFF, lo_next = cap_buf[il + 2] & 0x0FFF;
    const uint16_t hi_prev = cap_buf[il - 1] & 0x0FFF;
    if (hi > 3800 || hi_prev >= SAT || hi < 600) continue;
    if (abs((int)lo_next - (int)lo_prev) > 1) continue;  // only steady signal (LO and HI are 2 us apart)
    const bool rl = c.start_lo && !(c.gain_hi_idx && il >= c.gain_hi_idx);
    const float dl = (float)lo - z.lo[rl];
    if (dl < 20.0f) continue;
    sum += ((float)hi - z.hi[rl]) / dl;
    n++;
  }
  if (n >= 16) {
    const float g = sum / (float)n;
    if (g > 90.0f && g < 112.0f) return g;
  }
  return afe::G_HL;
}

// Rf ratio from the steady dark state just before and after the range switch.
float estimate_k_rf(const CaptureResult& c, const Zero& z) {
  if (!c.gain_hi_idx) return afe::K_RF;
  const uint32_t win = (uint32_t)(40.0f / c.sample_us) & ~1u;
  const uint32_t blank = ((uint32_t)(BLANK_US / c.sample_us) + 2) & ~1u;
  if (c.gain_hi_idx < win + 2 || c.gain_hi_idx + blank + win >= c.n) return afe::K_RF;
  float before = 0, after = 0;
  uint32_t nb = 0, na = 0;
  for (uint32_t i = c.gain_hi_idx - win + 1; i < c.gain_hi_idx; i += 2) {
    const uint16_t hi = cap_buf[i] & 0x0FFF;
    if (hi < SAT) { before += (float)hi - z.hi[1]; nb++; }
  }
  for (uint32_t i = c.gain_hi_idx + blank + 1; i < c.gain_hi_idx + blank + win; i += 2) {
    const uint16_t hi = cap_buf[i] & 0x0FFF;
    if (hi < SAT) { after += (float)hi - z.hi[0]; na++; }
  }
  if (nb < 4 || na < 4) return afe::K_RF;
  before /= (float)nb;
  after /= (float)na;
  if (before < 15.0f) return afe::K_RF;
  const float k = after / before;
  return (k > 8.0f && k < 12.0f) ? k : afe::K_RF;
}

// Threshold crossing with confirmation by the next point; interpolated in log(r).
struct Crossing {
  float thr;
  bool falling;
  float result = NAN;
  float cand = NAN;
  float t_prev = NAN, r_prev = NAN;

  void feed(float t, float r) {
    if (!isnan(result)) return;
    const bool beyond = falling ? (r <= thr) : (r >= thr);
    if (beyond) {
      if (!isnan(cand)) {
        result = cand;
        return;
      }
      if (isnan(t_prev)) cand = t;
      else if (r > 0 && r_prev > 0 && thr > 0 && r != r_prev) {
        float f = (logf(r_prev) - logf(thr)) / (logf(r_prev) - logf(r));
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        cand = t_prev + f * (t - t_prev);
      } else {
        cand = t;
      }
    } else {
      cand = NAN;
    }
    t_prev = t;
    r_prev = r;
  }
};

struct Binner {
  PointSink sink;
  float st = 0, sr = 0;
  uint32_t n = 0, nh = 0;
  void add(float t, float r, char ch) {
    st += t;
    sr += r;
    n++;
    if (ch == 'H') nh++;
  }
  void flush() {
    if (n) sink(st / (float)n, sr / (float)n, nh * 2 >= n ? 'H' : 'L');
    st = sr = 0;
    n = nh = 0;
  }
};
}  // namespace

float counts_to_na(float v) { return v * (afe::VREF / 4096.0f) / afe::RF_HI * 1e9f; }

float level_from_codes(float code_lo, const Zero& z, bool lo_range) {
  return (code_lo - z.lo[lo_range]) * (lo_range ? afe::K_RF : 1.0f);
}

void analyze_darken(const CaptureResult& c, const Zero& z, Analysis& a) {
  a.ir_inv = a.ir_period_us > 0 ? 1.0f / a.ir_period_us : 0.0f;
  a.g_hl = estimate_g_hl(c, z);
  a.k_rf = estimate_k_rf(c, z);
  PointGen pg{c, z, a.g_hl, a.k_rf};

  // reference: mean before the trigger
  float sum = 0;
  uint32_t n = 0;
  pg.run([&](float t, float v, char) {
    if (t >= -1.0f) return false;
    sum += v;
    n++;
    return true;
  });
  a.i_ref = n ? sum / (float)n : 0;
  if (a.i_ref <= 0) return;
  a.r_pre = 1.0f;

  // dark state: last quarter of the capture. IR light that gets to the sensor past the filter adds while the IR
  // is on. Flicker: the filter stays dark through the off phases, so they give the dark state, and on minus off
  // gives the IR light. Steady IR: the hardware cuts it after ~15-20 ms, so the tail is without IR, and the dark
  // state while the IR was still on (from 2 ms, the filter is settled by then) minus the tail gives the IR light.
  const uint32_t pairs = c.n / 2;
  float tail = 0, s_on = 0, s_off = 0;
  uint32_t n_on = 0, n_off = 0;
  n = 0;
  IrTrack tt{a};
  pg.run(
      [&](float t, float v, char) {
        tail += v;
        n++;
        a.t_end = t;
        const IrTrack::State s = tt.at(t);
        if (s == IrTrack::ON) {
          s_on += v;
          n_on++;
        } else if (s == IrTrack::OFF) {
          s_off += v;
          n_off++;
        }
        return true;
      },
      pairs * 3 / 4, pairs);
  a.r_tail = n ? tail / (float)n / a.i_ref : NAN;
  a.ir_add = 0;
  if (a.ir_period_us > 0 && n_on > 20 && n_off > 20) {
    a.r_tail = s_off / (float)n_off / a.i_ref;
    a.ir_add = fmaxf(0.0f, (s_on / (float)n_on - s_off / (float)n_off) / a.i_ref);
  } else if (a.ir_period_us <= 0 && a.t_end > 4.0f * a.ir_on_us) {
    float s = 0;
    uint32_t k = 0;
    pg.run([&](float t, float v, char) {
      if (t >= a.ir_on_us) return false;
      if (t >= 2000.0f) {
        s += v;
        k++;
      }
      return true;
    });
    if (k > 20 && isfinite(a.r_tail)) a.ir_add = fmaxf(0.0f, s / (float)k / a.i_ref - a.r_tail);
  }

  // crossings, only after the IR went on, with the IR light taken off. "3x dark" only when the filter really
  // darkened: with r_tail near 1 the threshold 3 r_tail lies above the light state and would be crossed at once.
  // A very dark state is a few SIG_HI codes above the zero, so keep the threshold off zero (2e-5 is DIN ~13).
  const bool darkened = isfinite(a.r_tail) && a.r_tail < NOT_DARK_R;
  const float thr3 = 3.0f * fmaxf(a.r_tail, 2e-5f);
  Crossing c90{0.9f, true}, c10{0.1f, true}, c3{thr3, true};
  IrTrack tc{a};
  pg.run([&](float t, float v, char) {
    if (t < 0) return true;
    const IrTrack::State s = tc.at(t);
    if (IrTrack::edge(s)) return true;
    const float r = tc.r(t, v, s);
    c90.feed(t, r);
    c10.feed(t, r);
    if (darkened) c3.feed(t, r);
    return (darkened && isnan(c3.result)) || isnan(c10.result) || isnan(c90.result);
  });
  a.t_start = c90.result;
  a.t10 = c10.result;
  a.t3x = c3.result;

  // EN 379: integral of r from IR on until 3x dark
  if (!isnan(a.t3x)) {
    float acc = 0, tp = 0, rp = 1.0f;
    IrTrack ti{a};
    pg.run([&](float t, float v, char) {
      if (t < 0) return true;
      const IrTrack::State s = ti.at(t);
      if (IrTrack::edge(s)) return true;  // skipped points: linear between their neighbours
      float r = ti.r(t, v, s);
      if (r < 0) r = 0;
      if (r > 1.5f) r = 1.5f;
      if (t > a.t3x) {
        acc += (a.t3x - tp) * (rp + thr3) * 0.5f;
        return false;
      }
      acc += (t - tp) * (rp + r) * 0.5f;
      tp = t;
      rp = r;
      return true;
    });
    a.ts = acc;
  }
}

void analyze_open(const CaptureResult& c, const Zero& z, Analysis& a) {
  a.g_hl = estimate_g_hl(c, z);
  a.k_rf = afe::K_RF;
  if (a.i_ref <= 0) return;
  PointGen pg{c, z, a.g_hl, a.k_rf};

  // dark state before IR off: the IR flickers during the hold and its light reaching the sensor adds in the on
  // phases (their phase is not known here), so take the lower quartile of 100 us means: the IR-off level
  constexpr int MAX_BINS = 1200;
  static float bins[MAX_BINS];
  int nb = 0;
  float sum = 0, bsum = 0, edge = NAN;
  uint32_t n = 0, bn = 0;
  pg.run([&](float t, float v, char) {
    if (t >= -1.0f) return false;
    sum += v;
    n++;
    if (isnan(edge)) edge = t + 100.0f;
    if (t >= edge) {
      if (bn && nb < MAX_BINS) bins[nb++] = bsum / (float)bn;
      bsum = 0;
      bn = 0;
      while (t >= edge) edge += 100.0f;
    }
    bsum += v;
    bn++;
    return true;
  });
  if (nb >= 8) {
    std::nth_element(bins, bins + nb / 4, bins + nb);
    a.r_pre = bins[nb / 4] / a.i_ref;
  } else {
    a.r_pre = n ? sum / (float)n / a.i_ref : NAN;
  }

  const uint32_t pairs = c.n / 2;
  float tail = 0;
  n = 0;
  pg.run(
      [&](float t, float v, char) {
        tail += v;
        n++;
        a.t_end = t;
        return true;
      },
      pairs * 3 / 4, pairs);
  a.r_tail = n ? tail / (float)n / a.i_ref : NAN;

  // Start of opening (3x dark): a very dark state is a few SIG_HI codes, so single points can reach 3x by noise, and
  // the first ~2 ms after IR off are still a little raised. Look at 1 ms means from 10 ms on: no filter opens sooner
  // (delays are 50 ms and more). 50 % and 90 % are far above the noise and use every point.
  constexpr float START_FROM_US = 10000.0f, BLOCK_US = 1000.0f;
  const float r_dark = (a.r_pre > 0) ? fmaxf(a.r_pre, 2e-5f) : 1e-4f;
  Crossing cs{3.0f * r_dark, false}, c50{0.5f, false}, c90{0.9f, false};
  float ks = 0, kt = 0, k_end = START_FROM_US + BLOCK_US;
  uint32_t kn = 0;
  pg.run([&](float t, float v, char) {
    if (t < 0) return true;
    const float r = v / a.i_ref;
    if (t >= START_FROM_US && isnan(cs.result)) {
      if (t >= k_end) {
        if (kn) cs.feed(kt / (float)kn, ks / (float)kn);
        ks = kt = 0;
        kn = 0;
        while (t >= k_end) k_end += BLOCK_US;
      }
      ks += r;
      kt += t;
      kn++;
    }
    c50.feed(t, r);
    c90.feed(t, r);
    return isnan(cs.result) || isnan(c50.result) || isnan(c90.result);
  });
  if (isnan(cs.result) && kn) cs.feed(kt / (float)kn, ks / (float)kn);
  a.t_open_start = cs.result;
  a.t_open50 = c50.result;
  a.t_open90 = c90.result;
}

float min_r_after_trigger(const CaptureResult& c, const Zero& z, float i_ref, float avg_us) {
  if (i_ref <= 0) return NAN;
  PointGen pg{c, z, afe::G_HL, afe::K_RF};
  float best = INFINITY, sum = 0, win_end = avg_us;
  uint32_t n = 0;
  pg.run([&](float t, float v, char) {
    if (t < 0) return true;
    if (t >= win_end) {
      if (n) best = fminf(best, sum / (float)n / i_ref);
      sum = 0;
      n = 0;
      while (t >= win_end) win_end += avg_us;
    }
    sum += v;
    n++;
    return true;
  });
  if (n) best = fminf(best, sum / (float)n / i_ref);
  return isinf(best) ? NAN : best;
}

float max_r_window(const CaptureResult& c, const Zero& z, float i_ref, float avg_us, float t_from, float t_to) {
  if (i_ref <= 0 || !(t_to > t_from)) return NAN;
  PointGen pg{c, z, afe::G_HL, afe::K_RF};
  float best = -INFINITY, sum = 0, win_end = NAN;
  uint32_t n = 0;
  pg.run([&](float t, float v, char) {
    if (t < t_from) return true;
    if (t >= t_to) return false;
    if (isnan(win_end)) win_end = t + avg_us;  // the first window starts at the first point
    if (t >= win_end) {
      if (n) best = fmaxf(best, sum / (float)n / i_ref);
      sum = 0;
      n = 0;
      while (t >= win_end) win_end += avg_us;
    }
    sum += v;
    n++;
    return true;
  });
  if (n) best = fmaxf(best, sum / (float)n / i_ref);
  return isinf(best) ? NAN : best;
}

void emit_curve_darken(const CaptureResult& c, const Zero& z, const Analysis& a, PointSink sink) {
  if (a.i_ref <= 0) return;
  PointGen pg{c, z, a.g_hl, a.k_rf};
  // full resolution over the transition; a filter that did not darken has none, so keep the curve short.
  // Up to 1 ms: with the IR light taken off, 3x dark can come late in the slow settling of the dark state.
  const bool darkened = isfinite(a.r_tail) && a.r_tail < NOT_DARK_R;
  float t_full = !darkened ? 300.0f : isnan(a.t3x) ? 1000.0f : 4.0f * a.t3x;
  if (t_full < 300.0f) t_full = 300.0f;
  if (t_full > 1000.0f) t_full = 1000.0f;
  Binner b{sink};
  float edge = -1e9f;
  bool pre_done = false;
  IrTrack tr{a};
  pg.run([&](float t, float v, char ch) {
    const IrTrack::State s = tr.at(t);
    if (IrTrack::edge(s)) return true;
    const float r = tr.r(t, v, s);  // the IR light taken off, as in the analysis
    if (t < 0) {  // pre-trigger: 20 us bins
      if (edge < -1e8f) edge = t + 20.0f;
      if (t >= edge) {
        b.flush();
        while (t >= edge) edge += 20.0f;
      }
      b.add(t, r, ch);
      return true;
    }
    if (!pre_done) {
      b.flush();
      pre_done = true;
      edge = t_full;
    }
    if (t <= t_full) {  // transition: every point
      sink(t, r, ch);
      return true;
    }
    if (t >= edge) {  // afterwards: ~47 bins per decade
      b.flush();
      while (t >= edge) edge *= 1.05f;
    }
    b.add(t, r, ch);
    return true;
  });
  b.flush();
}

void emit_curve_uniform(const CaptureResult& c, const Zero& z, const Analysis& a, uint32_t bins, PointSink sink) {
  if (a.i_ref <= 0 || bins == 0) return;
  PointGen pg{c, z, a.g_hl, a.k_rf};
  const float t0 = ((float)0 - (float)c.trig_idx) * c.sample_us;
  const float width = ((float)c.n * c.sample_us) / (float)bins;
  Binner b{sink};
  float edge = t0 + width;
  pg.run([&](float t, float v, char ch) {
    if (t >= edge) {
      b.flush();
      while (t >= edge) edge += width;
    }
    b.add(t, v / a.i_ref, ch);
    return true;
  });
  b.flush();
}
