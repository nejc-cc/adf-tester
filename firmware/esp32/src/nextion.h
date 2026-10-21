#pragma once
#include <Arduino.h>
#include <deque>
#include <functional>

// Nextion NX4832K035 on UART2 (115200). Texts are sent as UTF-8: generate the fonts with UTF-8 encoding.
class Nextion {
 public:
  using TouchFn = std::function<void(uint8_t page, uint8_t id)>;
  using ValFn = std::function<void(bool ok, int32_t v)>;

  void begin(TouchFn fn);
  void loop();
  void cmd(const String& c);
  void text(const char* obj, const String& s);
  void val(const char* obj, int32_t v);
  void page(uint8_t p);
  uint8_t current_page() const { return page_; }
  void get_val(const char* obj, ValFn cb);  // "get obj.val", answer arrives later
  bool alive() const { return alive_; }
  void pause(bool p) { paused_ = p; }  // a .tft upload owns the UART: no commands, no reading
  void reinit();                       // after the display restarted (new .tft)

 private:
  TouchFn touch_;
  std::deque<std::pair<ValFn, uint32_t>> pending_;
  uint8_t buf_[64];
  size_t len_ = 0;
  int ff_ = 0;
  uint8_t page_ = 0;
  bool alive_ = false;
  bool paused_ = false;
  void frame();
};

extern Nextion nex;

// Nextion RGB565 colours
namespace nexcol {
constexpr uint16_t BLACK = 0, WHITE = 65535, GRAY = 33840, DARK = 8452, YELLOW = 65504, CYAN = 2047,
                   ORANGE = 64512, RED = 63488, GREEN = 2016;
}
