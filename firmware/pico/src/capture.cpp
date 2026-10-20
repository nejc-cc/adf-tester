#include "capture.h"
#include <Arduino.h>
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/sync.h"
#include "hw.h"

uint16_t cap_buf[CAP_MAX] __attribute__((aligned(4)));

// The ADC converts back to back every 96 clk_adc cycles (48 MHz -> 2 us) in round robin SIG_LO, SIG_HI, SIG_LO ...
// DMA moves every result to cap_buf. The CPU watches the DMA counter and fires the IR exactly after
// trig_idx samples, so t = 0 is known to ~0.1 us relative to the sample grid.
bool __not_in_flash_func(capture_run)(const CaptureSpec& s, CaptureResult& res) {
  if (s.n < 4 || s.n > CAP_MAX || (s.n & 1) || (s.trig_idx & 1) || s.trig_idx >= s.n) return false;

  adc_run(false);
  adc_fifo_setup(false, false, 0, false, false);
  adc_fifo_drain();
  adc_select_input(1);
  adc_set_round_robin((1u << 1) | (1u << 2));
  const float div = s.sample_us <= 2.0f ? 0.0f : s.sample_us * 48.0f - 1.0f;
  adc_set_clkdiv(div);
  adc_fifo_setup(true, true, 1, false, false);

  const int ch = dma_claim_unused_channel(false);
  if (ch < 0) return false;
  dma_channel_config c = dma_channel_get_default_config(ch);
  channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
  channel_config_set_read_increment(&c, false);
  channel_config_set_write_increment(&c, true);
  channel_config_set_dreq(&c, DREQ_ADC);
  dma_channel_configure(ch, &c, cap_buf, &adc_hw->fifo, s.n, true);

  res.n = s.n;
  res.sample_us = s.sample_us <= 2.0f ? 2.0f : (div + 1.0f) / 48.0f;
  res.trig_idx = s.trig_idx;
  res.gain_hi_idx = 0;
  res.start_lo = gain_is_lo();
  res.trig_offset_us = afe::TRIG_LATENCY_US + (float)s.trig_delay_cycles / (float)clock_get_hz(clk_sys) * 1e6f;

  volatile uint32_t* tc = &dma_hw->ch[ch].transfer_count;
  uint32_t irq = 0;
  if (s.irq_off_until_trigger) irq = save_and_disable_interrupts();
  adc_run(true);
  if (s.action != TrigAction::None) {
    const uint32_t left = s.n - s.trig_idx;
    while (*tc > left) tight_loop_contents();
    if (s.trig_delay_cycles) busy_wait_at_least_cycles(s.trig_delay_cycles);
    if (s.action == TrigAction::IrOn) ir_fire();
    else ir_stop_fast();
  }
  if (s.irq_off_until_trigger) restore_interrupts(irq);

  if (s.gain_hi_idx && s.gain_hi_idx < s.n && res.start_lo) {
    const uint32_t left = s.n - s.gain_hi_idx;
    while (*tc > left) tight_loop_contents();
    sio_hw->gpio_clr = 1u << pin::GAIN_LO;
    res.gain_hi_idx = s.gain_hi_idx;
  }

  dma_channel_wait_for_finish_blocking(ch);
  adc_run(false);
  adc_fifo_setup(false, false, 0, false, false);
  adc_fifo_drain();
  adc_set_round_robin(0);
  adc_set_clkdiv(0);
  dma_channel_unclaim(ch);
  return true;
}
