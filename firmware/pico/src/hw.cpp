#include "hw.h"
#include <Arduino.h>
#include <math.h>
#include "hardware/adc.h"
#include "hardware/clocks.h"

namespace ir_detail {
volatile bool mod = false;
uint slice = 0;
}  // namespace ir_detail

namespace {
uint level_slice = 0;
uint level_wrap = 1249;
float level_ma = 0;
float mod_period_us = 0, mod_on_us = 10000.0f;
}  // namespace

float ir_period_us() { return mod_period_us; }
float ir_on_us() { return mod_on_us; }

void hw_init() {
  // outputs with safe defaults: IR off, white LED off, high gain, not ready
  gpio_init(pin::IR_TRIG);
  gpio_set_dir(pin::IR_TRIG, GPIO_OUT);
  gpio_put(pin::IR_TRIG, 0);
  gpio_init(pin::WLED_OFF);
  gpio_set_dir(pin::WLED_OFF, GPIO_OUT);
  gpio_put(pin::WLED_OFF, 1);
  gpio_init(pin::GAIN_LO);
  gpio_set_dir(pin::GAIN_LO, GPIO_OUT);
  gpio_put(pin::GAIN_LO, 0);
  gpio_init(pin::READY);
  gpio_set_dir(pin::READY, GPIO_OUT);
  gpio_put(pin::READY, 0);
  gpio_init(pin::START);
  gpio_set_dir(pin::START, GPIO_IN);
  gpio_pull_up(pin::START);
  gpio_init(pin::SMPS_PS);
  gpio_set_dir(pin::SMPS_PS, GPIO_OUT);
  gpio_put(pin::SMPS_PS, 1);
  gpio_init(pin::LED);
  gpio_set_dir(pin::LED, GPIO_OUT);

  // IR_LEVEL: 100 kHz PWM, duty = setpoint
  gpio_set_function(pin::IR_LEVEL, GPIO_FUNC_PWM);
  level_slice = pwm_gpio_to_slice_num(pin::IR_LEVEL);
  level_wrap = clock_get_hz(clk_sys) / 100000 - 1;
  pwm_config c = pwm_get_default_config();
  pwm_config_set_wrap(&c, level_wrap);
  pwm_init(level_slice, &c, true);
  pwm_set_gpio_level(pin::IR_LEVEL, 0);

  ir_detail::slice = pwm_gpio_to_slice_num(pin::IR_TRIG);

  adc_init();
  adc_gpio_init(pin::ADC_NTC);
  adc_gpio_init(pin::ADC_LO);
  adc_gpio_init(pin::ADC_HI);
}

void ir_set_ma(float ma) {
  if (ma < 0) ma = 0;
  if (ma > afe::IR_FULL_MA) ma = afe::IR_FULL_MA;
  level_ma = ma;
  pwm_set_gpio_level(pin::IR_LEVEL, (uint16_t)lroundf(ma / afe::IR_FULL_MA * (level_wrap + 1)));
}

float ir_get_ma() { return level_ma; }

void ir_prepare(uint16_t mod_hz, uint8_t duty_pct) {
  ir_off();
  ir_detail::mod = mod_hz > 0;
  mod_period_us = 0;
  mod_on_us = 10000.0f;
  if (!ir_detail::mod) return;
  const float fsys = (float)clock_get_hz(clk_sys);
  float div = fsys / ((float)mod_hz * 65536.0f);
  if (div < 1.0f) div = 1.0f;
  div = ceilf(div * 16.0f) / 16.0f;  // 8.4 fixed point
  uint32_t top = (uint32_t)lroundf(fsys / div / mod_hz) - 1;
  if (top > 65535) top = 65535;
  const uint32_t level = (top + 1) * duty_pct / 100;
  pwm_config c = pwm_get_default_config();
  pwm_config_set_clkdiv(&c, div);
  pwm_config_set_wrap(&c, top);
  pwm_init(ir_detail::slice, &c, false);
  pwm_set_chan_level(ir_detail::slice, pwm_gpio_to_channel(pin::IR_TRIG), (uint16_t)level);
  pwm_set_counter(ir_detail::slice, 0);
  const float tick_us = div / fsys * 1e6f;
  mod_period_us = (float)(top + 1) * tick_us;
  mod_on_us = (float)level * tick_us;
}

void ir_off() {
  ir_stop_fast();
  pwm_set_enabled(ir_detail::slice, false);
}

void wled(bool on) { gpio_put(pin::WLED_OFF, !on); }
void gain_lo(bool lo) { gpio_put(pin::GAIN_LO, lo); }
bool gain_is_lo() { return gpio_get_out_level(pin::GAIN_LO); }
void ready(bool r) { gpio_put(pin::READY, r); }
bool start_pressed() { return !gpio_get(pin::START); }
void status_led(bool on) { gpio_put(pin::LED, on); }

float adc_avg(uint input, uint n) {
  adc_set_round_robin(0);
  adc_select_input(input);
  (void)adc_read();
  (void)adc_read();
  uint32_t sum = 0;
  for (uint i = 0; i < n; i++) sum += adc_read();
  return (float)sum / (float)n;
}

float ntc_celsius() {
  const float code = adc_avg(0, 64);
  if (code > 4000.0f || code < 20.0f) return NAN;  // open or shorted
  const float r = afe::NTC_R_SERIES * code / (4096.0f - code);
  const float inv_t = 1.0f / 298.15f + logf(r / afe::NTC_R25) / afe::NTC_BETA;
  return 1.0f / inv_t - 273.15f;
}
