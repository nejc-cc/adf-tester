#pragma once
// Boot log in NVS: why each of the last starts happened and how far setup() got.
// A start that hangs or crashes shows up after the next reset with a stage short of "running".
// A start that never reaches this code (chip held in reset, download mode) leaves no entry at all.
#include <ArduinoJson.h>

namespace bootlog {
enum Stage : uint8_t { START = 1, FS, STORE, MASK, NET, AMBIENT, UI, WEB, PICO, RUNNING };

void begin();                     // first thing in setup(): opens a new entry
void stage(Stage s);              // setup() reached this step
void loop();                      // marks the start "running" after 10 s in loop()
const char* reason();             // why this start happened (power, ext, brownout, panic, ...)
void to_json(JsonArray a);        // last starts, newest first
}  // namespace bootlog
