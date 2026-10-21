#pragma once
#include <Arduino.h>

// WiFi: home network from saved credentials; if it does not connect in 15 s, own access point.
namespace net {
constexpr const char* AP_SSID = "ADF-Tester";
constexpr const char* AP_PASS = "adf-tester";  // shown on the Nextion WiFi page (QR) and in the README
constexpr const char* HOSTNAME = "adf-tester";  // http://adf-tester.local

void begin();
void loop();
bool is_ap();        // fallback: only the own access point is running
String ip();
String ssid();       // network name (home) or AP name
String home_ssid();  // saved home network, empty when none
bool sta_connected();
bool ap_active();    // own access point is on: fallback, or switched on from the display
String sta_ip();
String ap_ip();
void set_ap(bool on);  // display switch: on = access point next to the home network, off = home network only
void save(const String& ssid, const String& pass);  // stores and reboots
}  // namespace net
