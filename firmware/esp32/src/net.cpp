#include "net.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>

namespace net {
namespace {
bool ap_mode = false;    // fallback: home network did not connect
bool ap_forced = false;  // switched on from the display, runs next to the home network
uint32_t sta_started = 0;
String sta_ssid, sta_pass;

void start_ap() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  ap_mode = true;
  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);
}
}  // namespace

void begin() {
  Preferences p;
  p.begin("wifi", true);
  sta_ssid = p.getString("ssid", "");
  sta_pass = p.getString("pass", "");
  p.end();
  WiFi.setHostname(HOSTNAME);
  if (sta_ssid.isEmpty()) {
    start_ap();
    return;
  }
  WiFi.mode(WIFI_STA);
  // no modem sleep: with it the ESP32 only receives at the router's beacons (~12 KB/s, uploads stall)
  WiFi.setSleep(false);
  WiFi.begin(sta_ssid.c_str(), sta_pass.c_str());
  sta_started = millis();
}

void loop() {
  static bool announced = false;
  if (ap_mode) return;
  if (WiFi.status() == WL_CONNECTED) {
    if (!announced) {
      announced = true;
      MDNS.begin(HOSTNAME);
      MDNS.addService("http", "tcp", 80);
      configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    }
    return;
  }
  if (!announced && millis() - sta_started > 15000) start_ap();
}

bool is_ap() { return ap_mode; }

String ip() { return ap_mode ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }

String ssid() { return ap_mode ? String(AP_SSID) : sta_ssid; }

String home_ssid() { return sta_ssid; }

bool sta_connected() { return !ap_mode && WiFi.status() == WL_CONNECTED; }

bool ap_active() { return ap_mode || ap_forced; }

String sta_ip() { return WiFi.localIP().toString(); }

String ap_ip() { return WiFi.softAPIP().toString(); }

void set_ap(bool on) {
  if (on) {
    if (ap_active()) return;
    ap_forced = true;
    WiFi.mode(WIFI_AP_STA);  // keeps the home connection
    WiFi.softAP(AP_SSID, AP_PASS);
    return;
  }
  if (sta_ssid.isEmpty()) return;  // the access point is the only way in
  if (ap_mode) {                   // fallback: try the home network again (back to AP after 15 s)
    ap_mode = false;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(sta_ssid.c_str(), sta_pass.c_str());
    sta_started = millis();
    return;
  }
  ap_forced = false;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
}

void save(const String& s, const String& pass) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", s);
  p.putString("pass", pass);
  p.end();
  delay(200);
  ESP.restart();
}
}  // namespace net
