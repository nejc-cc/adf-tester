#include "nextion.h"
#include "pins.h"

Nextion nex;

void Nextion::begin(TouchFn fn) {
  touch_ = fn;
  Serial2.begin(115200, SERIAL_8N1, pin::NEX_RX, pin::NEX_TX);
  cmd("");          // flush a possibly partial command
  cmd("bkcmd=0");   // no acknowledge for every command
  cmd("sendme");    // answers 0x66 <page>: tells us the display is there
  page(0);
}

void Nextion::reinit() {
  len_ = 0;
  ff_ = 0;
  pending_.clear();
  cmd("");
  cmd("bkcmd=0");
  cmd("sendme");
}

void Nextion::cmd(const String& c) {
  if (paused_) return;
  Serial2.print(c);
  Serial2.write(0xFF);
  Serial2.write(0xFF);
  Serial2.write(0xFF);
}

void Nextion::text(const char* obj, const String& s) {
  String e;
  e.reserve(s.length() + 2);
  for (char ch : s) {
    if (ch == '"' || ch == '\\') e += '\\';
    e += ch;
  }
  cmd(String(obj) + ".txt=\"" + e + "\"");
}

void Nextion::val(const char* obj, int32_t v) { cmd(String(obj) + ".val=" + String(v)); }

void Nextion::page(uint8_t p) {
  page_ = p;
  cmd("page " + String(p));
}

void Nextion::get_val(const char* obj, ValFn cb) {
  pending_.emplace_back(cb, millis());
  cmd(String("get ") + obj + ".val");
}

void Nextion::loop() {
  if (paused_) return;
  while (Serial2.available()) {
    const uint8_t b = Serial2.read();
    if (len_ < sizeof buf_) buf_[len_++] = b;
    ff_ = (b == 0xFF) ? ff_ + 1 : 0;
    if (ff_ == 3) {
      if (len_ > 3) {
        len_ -= 3;
        frame();
      }
      len_ = 0;
      ff_ = 0;
    }
  }
  // drop numeric requests the display never answered
  while (!pending_.empty() && millis() - pending_.front().second > 500) {
    auto cb = pending_.front().first;
    pending_.pop_front();
    cb(false, 0);
  }
}

void Nextion::frame() {
  alive_ = true;
  switch (buf_[0]) {
    case 0x65:  // touch: page, component id, event (1 = press, 0 = release); we act on release only
      if (len_ >= 4 && buf_[3] == 0) {
        page_ = buf_[1];
        if (touch_) touch_(buf_[1], buf_[2]);
      }
      break;
    case 0x66:  // current page
      if (len_ >= 2) page_ = buf_[1];
      break;
    case 0x71:  // numeric value, little endian
      if (len_ >= 5 && !pending_.empty()) {
        const int32_t v = (int32_t)(buf_[1] | (buf_[2] << 8) | (buf_[3] << 16) | ((uint32_t)buf_[4] << 24));
        auto cb = pending_.front().first;
        pending_.pop_front();
        cb(true, v);
      }
      break;
    default:
      break;
  }
}
