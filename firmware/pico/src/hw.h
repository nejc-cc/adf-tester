#pragma once
#include <stdint.h>
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/structs/sio.h"
#include "pins.h"

// --- IR LED -----------------------------------------------------------------
// Current setpoint: IR_LEVEL PWM (100 kHz) filtered by R24/R26/C26 (~0.9 ms), so allow ~5 ms to settle.
void ir_set_ma(float ma);
float ir_get_ma();
// Flicker: mod_hz = 0 -> steady, else PWM on IR_TRIG. Call before ir_fire().
void ir_prepare(uint16_t mod_hz, uint8_t duty_pct);
// The flicker ir_prepare() really set up (the PWM divider rounds): period and on-time from ir_fire(), us.
// Steady IR: period 0, on-time = the time until the hardware cuts it (C12/R10, ~15-20 ms) as a safe 10 ms.
float ir_period_us();
float ir_on_us();

namespace ir_detail {
extern volatile bool mod;
extern uint slice;
}  // namespace ir_detail

// Turn the IR flash on. Called from the capture loop with interrupts off, so keep it in RAM and short.
static inline void __attribute__((always_inline)) ir_fire() {
  if (ir_detail::mod) {
    pwm_set_counter(ir_detail::slice, 0);
    pwm_set_enabled(ir_detail::slice, true);
    gpio_set_function(pin::IR_TRIG, GPIO_FUNC_PWM);
  } else {
    sio_hw->gpio_set = 1u << pin::IR_TRIG;
  }
}

static inline void __attribute__((always_inline)) ir_stop_fast() {
  gpio_set_function(pin::IR_TRIG, GPIO_FUNC_SIO);
  sio_hw->gpio_clr = 1u << pin::IR_TRIG;
}

void ir_off();  // ir_stop_fast() + PWM disabled

// --- white LED, TIA range, misc --------------------------------------------
void wled(bool on);
void gain_lo(bool lo);  // true = Rf 2.7k
bool gain_is_lo();
void ready(bool r);
bool start_pressed();   // raw level, active low
void status_led(bool on);

void hw_init();

// --- slow ADC reads (not during a capture) ----------------------------------
// average of n single conversions on ADC input 0..2 (first two discarded), raw 12-bit
float adc_avg(uint input, uint n);
float ntc_celsius();  // NAN when no NTC is connected
