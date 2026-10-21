#pragma once
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>

// Updates over WiFi from the web UI (firmware/README.md, "Posodobitve"):
// - ESP32: firmware.bin straight into the other OTA partition, then restart;
// - Pico: the file is stored on LittleFS and sent over the UART link in base64 chunks;
//   the Pico's Updater checks MD5 and its OTA bootloader installs it on the next start;
// - Nextion: the browser sends the .tft in 4096-byte blocks, the ESP32 passes them to the display
//   (upload protocol v1.2; the display may answer 0x08 + offset to skip data it already has).
// Progress goes to the web socket: {"ev":"pico_up",...} and {"ev":"nex_up",...}.
namespace ota {
void routes(AsyncWebServer& server);
void loop();
bool on_pico_event(JsonDocument& ev);  // true when the event belonged to a Pico update
bool nextion_busy();
}  // namespace ota
