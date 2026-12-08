#pragma once
#include <Arduino.h>
#include <deque>
#include <functional>

// Nextion NX4832K035 on UART2 (115200). Texts are sent as UTF-8: generate the fonts with UTF-8 encoding.
class Nextion {
 public:
  using TouchFn = std::function<void(uint8_t page, uint8_t id)>;
  using ValFn = std::function<void(bool ok, int32_t v)>;
  using TxtFn = std::function<void(bool ok, const String& s)>;
  using EventFn = std::function<void(uint8_t code)>;  // 0x86 went to sleep, 0x87 woke on a touch, 0x88 started

  void begin(TouchFn fn);
  void on_event(EventFn fn) { event_ = fn; }
  bool asleep() const { return asleep_; }
  void wake();  // sleep=0 (no 0x87 follows: the caller redraws)
  void loop();
  void cmd(const String& c);
  void text(const char* obj, const String& s);
  void val(const char* obj, int32_t v);
  void page(uint8_t p);
  uint8_t current_page() const { return page_; }
  void get_val(const char* obj, ValFn cb);  // "get obj.val", answer arrives later
  void get_txt(const char* obj, TxtFn cb);  // "get obj.txt"
  bool alive() const { return alive_; }
  void pause(bool p) { paused_ = p; }  // a .tft upload owns the UART: no commands, no reading
  void reinit();                       // after the display restarted (new .tft)
  // Recent sleep-related traffic for /api/display: "86", "87", "88", "p1"/"p0" (answer to get sleep), "p-" (no
  // answer), "t<page>.<id>.<ev>" (touch), "?<hex>" (a frame we do not know). Repeats are counted, not stored again.
  struct LogItem {
    String s;
    uint16_t n;
  };
  const std::deque<LogItem>& rx_log() const { return log_; }

 private:
  TouchFn touch_;
  EventFn event_;
  bool asleep_ = false;
  uint32_t woke_ms_ = 0;  // the touch that woke the display must not press what lies under the finger
  uint32_t sleep_poll_ms_ = 0;
  bool poll_dark_ = false;  // during this sleep, get sleep answered 1 or not at all
  std::deque<LogItem> log_;
  void note(const String& s);
  void woke();              // the display is awake again without us sending sleep=0
  struct Pending {
    ValFn val;
    TxtFn txt;
    uint32_t ms;
  };
  std::deque<Pending> pending_;  // answers come in the order of the requests
  uint8_t buf_[128];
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
