#pragma once
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>

// The room light through Home Assistant (firmware/README.md, "Luč v prostoru"). Before a measurement the ESP32
// switches the light off if it is on, waits until Home Assistant reports it off plus a settling time, and only then
// sends the measurement to the Pico. back_s seconds after the last measurement it switches the light on again, but
// only if it switched it off itself. START on the tester goes the same way (the Pico hands it over, "btn_ext").
// Address and token are entered on the web page or come from ha.txt on the SD card (kept in NVS; the file is
// overwritten and deleted); the web page never gets the token back.
namespace roomlight {
void begin();  // after store.begin(), before mail::begin() (which lists the .txt files left on the card)
void routes(AsyncWebServer& server);
void loop();
// A measurement command for the Pico (JSON line): sent now when the feature is off, otherwise once the room is dark.
// False when a measurement is already waiting for the light or running.
bool start(const String& cmd);
void cancel();   // abort: a measurement still waiting for the light is dropped
bool waiting();  // a measurement waits for the light
void on_pico_event(JsonDocument& ev);  // hello / pong: send btn_ext again; button with ext: START on the tester
void meta(JsonDocument& d);            // "room_light" in the meta line of the measurement that is starting
}  // namespace roomlight
