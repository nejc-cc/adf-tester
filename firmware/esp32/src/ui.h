#pragma once
#include <ArduinoJson.h>

// Nextion user interface (pages and component IDs: firmware/README.md).
namespace ui {
void begin();
void loop();
void on_pico_event(JsonDocument& ev);  // busy, progress, step, result, error, calibrated, light, done
void on_saved(uint32_t id);
void notice(const String& s);  // a line in the status field of the main page
void refresh();  // display restarted: open the main page again
uint32_t ts_limit();  // t_s limit from the settings page (µs), 0 = none; a mask's own limit takes precedence

// display brightness (10..100 %) and sleep after that many seconds without a touch (0 = never); stored in NVS.
// set_display is called from the web task: the main loop saves and sends it.
void set_display(int dim, int sleep_s);
void display_json(JsonDocument& out);  // {"dim","sleep_s","asleep"}
}  // namespace ui
