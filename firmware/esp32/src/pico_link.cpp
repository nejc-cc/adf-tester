#include "pico_link.h"
#include "pins.h"

PicoLink pico;

void PicoLink::begin(EventFn fn) {
  fn_ = fn;
  pinMode(pin::PICO_READY, INPUT);
  pinMode(pin::PICO_RUN, OUTPUT);
  digitalWrite(pin::PICO_RUN, LOW);
  pinMode(pin::START, OUTPUT_OPEN_DRAIN);
  digitalWrite(pin::START, HIGH);  // released
  Serial1.setRxBufferSize(16384);
  Serial1.begin(921600, SERIAL_8N1, pin::PICO_RX, pin::PICO_TX);
  send("{\"cmd\":\"ping\"}");
  send("{\"cmd\":\"get_config\"}");
}

void PicoLink::loop() {
  if (start_release_ && (int32_t)(millis() - start_release_) >= 0) {
    digitalWrite(pin::START, HIGH);
    start_release_ = 0;
  }
  while (Serial1.available()) {
    const char c = (char)Serial1.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buf_[len_] = 0;
      if (len_ && !overflow_) handle_line();
      len_ = 0;
      overflow_ = false;
      continue;
    }
    if (len_ + 1 < sizeof buf_) buf_[len_++] = c;
    else overflow_ = true;
  }
}

void PicoLink::handle_line() {
  last_rx_ = millis();
  JsonDocument doc;
  if (deserializeJson(doc, buf_)) return;
  const char* ev = doc["ev"] | "";
  if (!strcmp(ev, "busy")) busy_ = true;
  else if (!strcmp(ev, "done")) busy_ = false;
  else if (!strcmp(ev, "pong") || !strcmp(ev, "hello")) {
    fw_ = (const char*)(doc["fw"] | "");
    busy_ = false;
  } else if (!strcmp(ev, "config")) {
    config_ = "";
    serializeJson(doc["cfg"], config_);
  }
  if (fn_) fn_(buf_, doc);
}

void PicoLink::send(const char* json) {
  Serial1.print(json);
  Serial1.print('\n');
}

void PicoLink::reset() {
  digitalWrite(pin::PICO_RUN, HIGH);
  delay(50);
  digitalWrite(pin::PICO_RUN, LOW);
  busy_ = false;
}

void PicoLink::press_start() {
  digitalWrite(pin::START, LOW);
  start_release_ = millis() + 100;
}

bool PicoLink::ready() const { return digitalRead(pin::PICO_READY); }
