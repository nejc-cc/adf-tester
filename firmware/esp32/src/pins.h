#pragma once

// ESP32-S3-Zero pin map (see hardware/ADF_tester.kicad_sch)
namespace pin {
constexpr int PICO_TX = 12;     // UART1 TX -> Pico GP1
constexpr int PICO_RX = 13;     // UART1 RX <- Pico GP0
constexpr int PICO_READY = 11;  // <- Pico GP2, 1 = idle
constexpr int START = 10;       // -> Pico GP3 via R20 (1k); only ever pulled low (open drain)
constexpr int PICO_RUN = 6;     // ESP_RUN -> Q1: 1 = Pico held in reset
constexpr int I2C_SDA = 4;      // J9 Qwiic
constexpr int I2C_SCL = 5;
constexpr int NEX_RX = 7;       // UART2 RX <- Nextion TX (J10 pin 2)
constexpr int NEX_TX = 8;       // UART2 TX -> Nextion RX (J10 pin 3)
constexpr int RGB_LED = 21;     // WS2812 on the module
// microSD reader (SPI), wired to the module's extra pads (not on the PCB); 5V and GND from the module pins
constexpr int SD_SCK = 14;
constexpr int SD_MOSI = 15;
constexpr int SD_MISO = 16;
constexpr int SD_CS = 17;
}  // namespace pin
