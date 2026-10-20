#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <functional>

// UART1 link to the Pico: JSON lines in both directions (921600 baud).
class PicoLink {
 public:
  using EventFn = std::function<void(const char* line, JsonDocument& ev)>;

  void begin(EventFn fn);
  void loop();                 // read lines, call the event handler
  void send(const char* json); // one command (without newline)
  void reset();                // pulse RUN low via Q1
  void press_start();          // pull START low for 100 ms (same as the button)
  bool ready() const;          // READY pin
  bool busy() const { return busy_; }
  const String& fw() const { return fw_; }
  const String& config_json() const { return config_; }  // last {"ir_ma":...} object from the Pico
  uint32_t last_rx_ms() const { return last_rx_; }

 private:
  EventFn fn_;
  char buf_[8192];
  size_t len_ = 0;
  bool overflow_ = false;
  bool busy_ = false;
  String fw_;
  String config_;
  uint32_t last_rx_ = 0;
  uint32_t start_release_ = 0;
  void handle_line();
};

extern PicoLink pico;
