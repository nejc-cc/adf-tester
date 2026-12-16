#pragma once
#include <ArduinoJson.h>

// Nextion user interface (pages and component IDs: firmware/README.md).
namespace ui {
void begin();
void loop();
void on_pico_event(JsonDocument& ev);  // busy, progress, step, result, error, calibrated, light, done
void on_saved(uint32_t id);
void notice(const String& sl, const String& en);  // a line in the status field of the main page, in the display language
void refresh();  // display restarted: open the main page again
uint32_t ts_limit();  // t_s limit from the settings page (µs), 0 = none; a mask's own limit takes precedence

// display brightness (10..100 %), sleep after that many seconds without a touch (0 = never) and language
// (1 = English, 0 = Slovenian); a negative value keeps that setting. Stored in NVS.
// set_display is called from the web task: the main loop saves and sends it.
void set_display(int dim, int sleep_s, int lang = -1);
void display_json(JsonDocument& out);  // {"dim","sleep_s","lang":"en"|"sl","asleep","rx"}
}  // namespace ui
