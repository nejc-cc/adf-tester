#include "proto.h"
#include <Arduino.h>
#include <math.h>
#include "pins.h"

namespace {
bool first = true;

void w(const char* s) {
  Serial1.print(s);
  if (Serial) Serial.print(s);
}

void wc(char c) {
  Serial1.write(c);
  if (Serial) Serial.write(c);
}

// Fixed-point float formatting without printf float support; NAN/INF -> null.
void wf(float v, int decimals) {
  if (!isfinite(v)) {
    w("null");
    return;
  }
  char buf[24];
  if (v < 0) {
    wc('-');
    v = -v;
  }
  uint32_t scale = 1;
  for (int i = 0; i < decimals; i++) scale *= 10;
  const double x = (double)v * scale + 0.5;
  if (x > 4.0e9) {  // too large for fixed point: print integer part only
    snprintf(buf, sizeof buf, "%lu", (unsigned long)v);
    w(buf);
    return;
  }
  const uint32_t q = (uint32_t)x;
  snprintf(buf, sizeof buf, "%lu", (unsigned long)(q / scale));
  w(buf);
  if (decimals > 0) {
    snprintf(buf, sizeof buf, ".%0*lu", decimals, (unsigned long)(q % scale));
    w(buf);
  }
}

void sep() {
  if (!first) wc(',');
  first = false;
}

// --- curve chunking ---------------------------------------------------------
constexpr int CHUNK = 200;
int32_t ct[CHUNK];
int32_t cr[CHUNK];
char cc[CHUNK + 1];
int cn = 0;
uint8_t c_run = 0;
uint16_t c_seq = 0;
const char* c_part = nullptr;

void curve_flush(bool last) {
  out::begin("curve");
  out::num("run", c_run);
  if (c_part) out::str("part", c_part);
  out::num("seq", c_seq++);
  out::boolean("last", last);
  out::key("t");
  wc('[');
  for (int i = 0; i < cn; i++) {
    char b[16];
    snprintf(b, sizeof b, i ? ",%ld" : "%ld", (long)ct[i]);
    w(b);
  }
  wc(']');
  out::key("r");
  wc('[');
  for (int i = 0; i < cn; i++) {
    char b[16];
    snprintf(b, sizeof b, i ? ",%ld" : "%ld", (long)cr[i]);
    w(b);
  }
  wc(']');
  cc[cn] = 0;
  out::str("c", cc);
  out::end();
  cn = 0;
}

// --- input lines --------------------------------------------------------------
struct LineIn {
  Stream& s;
  char buf[512];
  size_t len = 0;
  bool overflow = false;
  bool poll() {
    while (s.available()) {
      const char ch = (char)s.read();
      if (ch == '\r') continue;
      if (ch == '\n') {
        buf[len] = 0;
        const bool ok = len > 0 && !overflow;
        len = 0;
        overflow = false;
        if (ok) return true;
        continue;
      }
      if (len + 1 < sizeof buf) buf[len++] = ch;
      else overflow = true;
    }
    return false;
  }
};

LineIn usb_in{Serial};
LineIn esp_in{Serial1};
}  // namespace

namespace out {
void begin(const char* ev) {
  first = true;
  wc('{');
  str("ev", ev);
}
void key(const char* k) {
  sep();
  wc('"');
  w(k);
  w("\":");
}
void str(const char* k, const char* v) {
  key(k);
  wc('"');
  for (const char* p = v; *p; p++) {
    if (*p == '"' || *p == '\\') wc('\\');
    wc(*p);
  }
  wc('"');
}
void num(const char* k, int32_t v) {
  key(k);
  rawi(v);
}
void fnum(const char* k, float v, int decimals) {
  key(k);
  wf(v, decimals);
}
void boolean(const char* k, bool v) {
  key(k);
  w(v ? "true" : "false");
}
void raw(const char* s) { w(s); }
void rawf(float v, int decimals) { wf(v, decimals); }
void rawi(int32_t v) {
  char b[16];
  snprintf(b, sizeof b, "%ld", (long)v);
  w(b);
}
void end() {
  w("}\n");
  Serial1.flush();
}
void error(const char* code, const char* msg) {
  begin("error");
  str("code", code);
  str("msg", msg);
  end();
}
}  // namespace out

void curve_begin(uint8_t run, const char* part) {
  c_run = run;
  c_part = part;
  c_seq = 0;
  cn = 0;
}

void curve_point(float t_us, float r, char ch) {
  if (cn == CHUNK) curve_flush(false);
  ct[cn] = (int32_t)lroundf(t_us * 10.0f);
  float ppb = r * 1e9f;
  if (ppb > 2.0e9f) ppb = 2.0e9f;
  if (ppb < -2.0e9f) ppb = -2.0e9f;
  cr[cn] = (int32_t)lroundf(ppb);
  cc[cn] = ch;
  cn++;
}

void curve_end() { curve_flush(true); }

void proto_begin() {
  Serial.begin(115200);
  Serial1.setTX(pin::UART_TX);
  Serial1.setRX(pin::UART_RX);
  Serial1.setFIFOSize(2048);
  Serial1.begin(921600);
}

bool proto_poll(JsonDocument& doc) {
  LineIn* src = nullptr;
  if (esp_in.poll()) src = &esp_in;
  else if (usb_in.poll()) src = &usb_in;
  if (!src) return false;
  const DeserializationError e = deserializeJson(doc, src->buf);
  if (e) {
    out::error("json", "Neveljaven ukaz (JSON).");
    return false;
  }
  return true;
}
