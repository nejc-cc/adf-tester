#pragma once
#include <stdint.h>

// Pico pin map (see hardware/ADF_tester.kicad_sch)
namespace pin {
constexpr uint8_t UART_TX = 0;    // -> ESP32 GP13 (RX1)
constexpr uint8_t UART_RX = 1;    // <- ESP32 GP12 (TX1)
constexpr uint8_t READY = 2;      // -> ESP32 GP11, 1 = idle
constexpr uint8_t START = 3;      // <- SW1, J8, ESP32 GP10 via R20; active low
constexpr uint8_t IR_TRIG = 4;    // -> Q5 gate via C12 (DC pulse limited to ~15 ms by hardware); PWM slice 2A
constexpr uint8_t WLED_OFF = 5;   // -> Q4, 1 = white LED off
constexpr uint8_t GAIN_LO = 12;   // -> U9 TMUX1101, 1 = Rf 2.7k, 0 = Rf 27k
constexpr uint8_t IR_LEVEL = 13;  // PWM 100 kHz -> RC -> U8 setpoint, 300 mA full scale; PWM slice 6B
constexpr uint8_t SMPS_PS = 23;   // 1 = SMPS PWM mode (less ripple)
constexpr uint8_t LED = 25;       // on-board LED
constexpr uint8_t ADC_NTC = 26;   // ADC0
constexpr uint8_t ADC_LO = 27;    // ADC1, SIG_LO (x1)
constexpr uint8_t ADC_HI = 28;    // ADC2, SIG_HI (x101)
}  // namespace pin

// Analog front end (nominal; ratios are re-measured from every capture)
namespace afe {
constexpr float VREF = 3.0f;          // LM4040 on ADC_VREF
constexpr float RF_HI = 27000.0f;     // GAIN_LO = 0
constexpr float RF_LO = 2700.0f;      // GAIN_LO = 1 (27k || 3k)
constexpr float G_HL = 101.0f;        // SIG_HI / SIG_LO
constexpr float K_RF = RF_HI / RF_LO; // 10
constexpr float IR_FULL_MA = 300.0f;  // IR current at 100 % PWM (0.3 V / 1 ohm)
constexpr float NTC_R_SERIES = 10000.0f;
constexpr float NTC_R25 = 10000.0f;
constexpr float NTC_BETA = 3977.0f;   // NTCLE100E3103JB0 B25/85
// group delay of the analog chain per channel and range (photodiode + TIA + x101 + RC 1k/1n), microseconds
constexpr float DELAY_LO_HI_GAIN = 0.5f + 0.41f + 1.0f;
constexpr float DELAY_LO_LO_GAIN = 0.5f + 0.17f + 1.0f;
constexpr float DELAY_HI_HI_GAIN = DELAY_LO_HI_GAIN + 0.32f;
constexpr float DELAY_HI_LO_GAIN = DELAY_LO_LO_GAIN + 0.32f;
constexpr float TRIG_LATENCY_US = 0.1f;  // DMA count -> GPIO write
}  // namespace afe
