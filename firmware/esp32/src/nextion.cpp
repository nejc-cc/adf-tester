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
  asleep_ = false;
  woke_ms_ = 0;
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

void Nextion::wake() {
  if (!asleep_) return;
  cmd("sleep=0");
  asleep_ = false;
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
  pending_.push_back({cb, nullptr, millis()});
  cmd(String("get ") + obj + ".val");
}

void Nextion::get_txt(const char* obj, TxtFn cb) {
  pending_.push_back({nullptr, cb, millis()});
  cmd(String("get ") + obj + ".txt");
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
  // A touch wakes the display (thup=1), but the 0x87 it should report does not always reach us:
  // while it sleeps, ask it once a second. Serial traffic does not wake it (usup stays 0). Only a change
  // counts as waking (1 or no answer, then 0): what the display answers while asleep is not documented.
  if (asleep_ && millis() - sleep_poll_ms_ >= 1000) {
    sleep_poll_ms_ = millis();
    pending_.push_back({[this](bool ok, int32_t v) {
                          note(!ok ? "p-" : v ? "p1" : "p0");
                          if (!asleep_) return;
                          if (!ok || v) poll_dark_ = true;
                          else if (poll_dark_) woke();
                        },
                        nullptr, millis()});
    cmd("get sleep");
  }
  // drop requests the display never answered
  while (!pending_.empty() && millis() - pending_.front().ms > 500) {
    Pending p = pending_.front();
    pending_.pop_front();
    if (p.val) p.val(false, 0);
    if (p.txt) p.txt(false, String());
  }
}

void Nextion::note(const String& s) {
  if (!log_.empty() && log_.back().s == s) {
    if (log_.back().n < 65535) log_.back().n++;
    return;
  }
  log_.push_back({s, 1});
  while (log_.size() > 24) log_.pop_front();
}

void Nextion::woke() {
  asleep_ = false;
  if (event_) event_(0x87);
}

void Nextion::frame() {
  alive_ = true;
  switch (buf_[0]) {
    case 0x65:  // touch: page, component id, event (1 = press, 0 = release); we act on release only
      if (len_ >= 4) note("t" + String(buf_[1]) + "." + String(buf_[2]) + "." + String(buf_[3]));
      if (asleep_) woke();  // a touch event means it is awake, whatever we missed
      if (woke_ms_ && millis() - woke_ms_ < 800) break;  // the release of the touch that woke the display
      woke_ms_ = 0;
      if (len_ >= 4 && buf_[3] == 0) {
        page_ = buf_[1];
        if (touch_) touch_(buf_[1], buf_[2]);
      }
      break;
    case 0x86:  // went to sleep (thsp: no touch for that long)
      note("86");
      asleep_ = true;
      poll_dark_ = false;
      if (event_) event_(0x86);
      break;
    case 0x68:  // touch while asleep (x, y, press/release); with thup=1 it wakes, 0x87 may follow or not
      note("68");
      if (asleep_) {
        woke_ms_ = millis() | 1;
        woke();
      }
      break;
    case 0x87:  // woke up on a touch (thup=1)
      note("87");
      woke_ms_ = millis() | 1;
      woke();
      break;
    case 0x88:  // started (power-on or reset): its system variables are back at their defaults
      note("88");
      asleep_ = false;
      if (event_) event_(0x88);
      break;
    case 0x66:  // current page
      if (len_ >= 2) page_ = buf_[1];
      break;
    case 0x71:  // numeric value, little endian
      if (len_ >= 5 && !pending_.empty()) {
        const int32_t v = (int32_t)(buf_[1] | (buf_[2] << 8) | (buf_[3] << 16) | ((uint32_t)buf_[4] << 24));
        Pending p = pending_.front();
        pending_.pop_front();
        if (p.val) p.val(true, v);
        else if (p.txt) p.txt(false, String());
      }
      break;
    case 0x70:  // string (UTF-8), up to the terminator
      if (!pending_.empty()) {
        String s;
        for (size_t i = 1; i < len_; i++) s += (char)buf_[i];
        Pending p = pending_.front();
        pending_.pop_front();
        if (p.txt) p.txt(true, s);
        else if (p.val) p.val(false, 0);
      }
      break;
    default: {
      String h = "?";
      for (size_t i = 0; i < len_ && i < 8; i++) h += (buf_[i] < 16 ? "0" : "") + String(buf_[i], HEX) + " ";
      h.trim();
      note(h);
      break;
    }
  }
}
