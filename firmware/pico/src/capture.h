#pragma once
#include <stdint.h>

// Buffer of raw ADC codes, alternating SIG_LO (even index) and SIG_HI (odd index).
constexpr uint32_t CAP_MAX = 60000;  // 120 KB
extern uint16_t cap_buf[CAP_MAX];

enum class TrigAction : uint8_t { None, IrOn, IrOff };

struct CaptureSpec {
  uint32_t n = 0;               // samples (even, <= CAP_MAX)
  float sample_us = 2.0f;       // conversion period, >= 2 us (500 ksps)
  uint32_t trig_idx = 0;        // trigger after this many samples (even)
  uint32_t trig_delay_cycles = 0;  // extra delay after the trigger sample, sys clock cycles (equivalent-time sampling)
  TrigAction action = TrigAction::None;
  uint32_t gain_hi_idx = 0;     // switch GAIN_LO -> 0 (Rf 27k) after this many samples, 0 = never
  bool irq_off_until_trigger = true;  // exact trigger timing; only for short pre-trigger windows
};

struct CaptureResult {
  uint32_t n = 0;
  float sample_us = 2.0f;
  uint32_t trig_idx = 0;
  float trig_offset_us = 0;     // trigger time after sample trig_idx was taken
  uint32_t gain_hi_idx = 0;     // 0 = no switch
  bool start_lo = false;        // GAIN_LO at capture start
};

bool capture_run(const CaptureSpec& spec, CaptureResult& res);
