#pragma once
#include <ArduinoJson.h>

// Nextion user interface (pages and component IDs: firmware/README.md).
namespace ui {
void begin();
void loop();
void on_pico_event(JsonDocument& ev);  // busy, progress, step, result, error, calibrated, light, done
void on_saved(uint32_t id);
void refresh();  // display restarted: open the main page again
}  // namespace ui
