#pragma once
#include <Arduino.h>

// WiFi: home network from saved credentials; if it does not connect in 15 s, own access point.
namespace net {
constexpr const char* AP_SSID = "ADF-Tester";
constexpr const char* AP_PASS = "adf-tester";  // shown on the Nextion settings page and in the README
constexpr const char* HOSTNAME = "adf-tester";  // http://adf-tester.local

void begin();
void loop();
bool is_ap();
String ip();
String ssid();       // network name (home) or AP name
void save(const String& ssid, const String& pass);  // stores and reboots
}  // namespace net
