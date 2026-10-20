#pragma once
#include <Arduino.h>

// HTTP server: web UI from LittleFS (/www), measurements (/m), REST API (/api/...), live events (/ws).
namespace web {
void begin();
void loop();                       // runs queued actions in the main task
void broadcast(const char* line);  // forward a Pico event line to all browsers
}  // namespace web
