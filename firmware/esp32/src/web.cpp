#include "web.h"
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <deque>
#include <esp_system.h>
#include <mutex>
#include <vector>
#include <sys/time.h>
#include "ambient.h"
#include "bootlog.h"
#include "mail.h"
#include "mask.h"
#include "net.h"
#include "ota.h"
#include "pico_link.h"
#include "roomlight.h"
#include "store.h"
#include "ui.h"
#include "www_files.h"

namespace web {
namespace {
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Requests arrive in the async_tcp task; everything that touches the Pico link or the file system
// is queued and executed in the main loop.
struct Action {
  enum Kind { PicoCmd, Delete, PicoReset, Wifi, EditMask } kind;
  String a, b;
  uint32_t id = 0;
};
std::deque<Action> queue_;
std::mutex mtx;

void enqueue(Action a) {
  std::lock_guard<std::mutex> l(mtx);
  if (queue_.size() < 16) queue_.push_back(std::move(a));
}

String status_json() {
  JsonDocument d;
  d["fw"] = FW_VERSION;
  d["wifi"]["ap"] = net::is_ap();
  d["wifi"]["ssid"] = net::ssid();
  d["wifi"]["ip"] = net::ip();
  d["pico"]["fw"] = pico.fw();
  d["pico"]["ready"] = pico.ready();
  d["pico"]["busy"] = pico.busy();
  d["pico"]["seen_ms"] = millis() - pico.last_rx_ms();
  if (isfinite(ambient.celsius())) d["amb"]["c"] = ambient.celsius();
  if (isfinite(ambient.humidity())) d["amb"]["rh"] = ambient.humidity();
  d["amb"]["sensor"] = ambient.sensor();
  d["fs"]["used"] = store.used_bytes();  // measurement storage: the SD card or LittleFS
  d["fs"]["total"] = store.total_bytes();
  d["fs"]["sd"] = store.on_card();
  d["time"] = (uint32_t)time(nullptr);
  d["up_s"] = millis() / 1000;
  d["reset"] = bootlog::reason();  // why this start happened
  bootlog::to_json(d["boots"].to<JsonArray>());
  String s;
  serializeJson(d, s);
  return s;
}

bool allowed(const char* cmd) {
  static const char* const ok[] = {"darken", "open", "cycle", "threshold", "light", "calibrate", "abort",
                                   "status", "ping", "get_config", "bootsel", "live"};
  for (auto c : ok)
    if (!strcmp(cmd, c)) return true;
  return false;
}

// commands that use the sensor go through the room light (roomlight.h) first
bool uses_sensor(const char* cmd) {
  static const char* const s[] = {"darken", "open", "cycle", "threshold", "light", "calibrate"};
  for (auto c : s)
    if (!strcmp(cmd, c)) return true;
  return false;
}

void pico_cmd(const String& json) {
  JsonDocument d;
  deserializeJson(d, json);
  const char* cmd = d["cmd"] | "";
  if (!strcmp(cmd, "abort")) roomlight::cancel();
  if (!uses_sensor(cmd)) return pico.send(json.c_str());
  if (!roomlight::start(json)) broadcast("{\"ev\":\"error\",\"code\":\"busy\",\"msg\":\"Meritev že poteka.\"}");
}
}  // namespace

void begin() {
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void*, uint8_t*, size_t) {
    if (type == WS_EVT_CONNECT) {
      client->text("{\"ev\":\"hello_web\",\"status\":" + status_json() + ",\"cfg\":" +
                   (pico.config_json().isEmpty() ? String("null") : pico.config_json()) + "}");
    }
  });
  server.addHandler(&ws);

  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "application/json", status_json()); });
  server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* r) {
    r->send(200, "application/json", pico.config_json().isEmpty() ? String("{}") : pico.config_json());
  });
  server.on("/api/list", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "application/json", store.index_json()); });

  server.addHandler(new AsyncCallbackJsonWebHandler("/api/cmd", [](AsyncWebServerRequest* r, JsonVariant& j) {
    const char* cmd = j["cmd"] | "";
    if (!allowed(cmd)) return r->send(400, "application/json", "{\"error\":\"cmd\"}");
    if ((pico.busy() || roomlight::waiting()) && strcmp(cmd, "abort") && strcmp(cmd, "status") && strcmp(cmd, "ping"))
      return r->send(409, "application/json", "{\"error\":\"busy\"}");
    String s;
    serializeJson(j, s);
    enqueue({Action::PicoCmd, s});
    r->send(202, "application/json", "{}");
  }));
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/config", [](AsyncWebServerRequest* r, JsonVariant& j) {
    JsonDocument d;
    d.set(j);
    d["cmd"] = "config";
    String s;
    serializeJson(d, s);
    enqueue({Action::PicoCmd, s});
    r->send(202, "application/json", "{}");
  }));
  // display brightness, sleep timer and language (ui::set_display; the main loop sends and saves them)
  server.on("/api/display", HTTP_GET, [](AsyncWebServerRequest* r) {
    JsonDocument d;
    ui::display_json(d);
    String s;
    serializeJson(d, s);
    r->send(200, "application/json", s);
  });
  // any of {"dim", "sleep_s", "lang":"en"|"sl"}; what is missing stays
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/display", [](AsyncWebServerRequest* r, JsonVariant& j) {
    JsonVariant dim = j["dim"], sleep_s = j["sleep_s"], lang = j["lang"];
    const char* l = lang | "";
    const bool bad = (!dim.isNull() && !dim.is<int>()) || (!sleep_s.isNull() && !sleep_s.is<int>()) ||
                     (!lang.isNull() && strcmp(l, "en") && strcmp(l, "sl"));
    if (bad || (dim.isNull() && sleep_s.isNull() && lang.isNull()))
      return r->send(400, "application/json", "{\"error\":\"value\"}");
    ui::set_display(dim.isNull() ? -1 : max(0, dim.as<int>()), sleep_s.isNull() ? -1 : max(0, sleep_s.as<int>()),
                    lang.isNull() ? -1 : !strcmp(l, "en"));
    r->send(202, "application/json", "{}");
  }));
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/wifi", [](AsyncWebServerRequest* r, JsonVariant& j) {
    const String ssid = j["ssid"] | "";
    if (ssid.isEmpty()) return r->send(400, "application/json", "{\"error\":\"ssid\"}");
    enqueue({Action::Wifi, ssid, String((const char*)(j["pass"] | ""))});
    r->send(202, "application/json", "{}");
  }));
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/time", [](AsyncWebServerRequest* r, JsonVariant& j) {
    const uint32_t epoch = j["epoch"] | 0;
    if (epoch > 1700000000u && time(nullptr) < 1700000000) {  // only when NTP did not set the clock
      timeval tv{(time_t)epoch, 0};
      settimeofday(&tv, nullptr);
    }
    r->send(200, "application/json", "{}");
  }));
  // ?id=5 or ?ids=5,7,9 (bulk delete from the history); not during a test: flash writes would stall the Pico link
  server.on("/api/m", HTTP_DELETE, [](AsyncWebServerRequest* r) {
    const char* key = r->hasParam("ids") ? "ids" : r->hasParam("id") ? "id" : nullptr;
    if (!key) return r->send(400);
    if (pico.busy()) return r->send(409, "application/json", "{\"error\":\"busy\"}");
    Action a{Action::Delete};
    a.a = r->getParam(key)->value();
    enqueue(a);
    r->send(202, "application/json", "{}");
  });
  server.on("/api/pico_reset", HTTP_POST, [](AsyncWebServerRequest* r) {
    enqueue({Action::PicoReset});
    r->send(202, "application/json", "{}");
  });

  // the filter under test and the saved profiles
  server.on("/api/mask", HTTP_GET, [](AsyncWebServerRequest* r) {
    JsonDocument d, c, p;
    mask::current(c);
    mask::profiles(p);
    d["cur"] = c;
    d["profiles"] = p;
    String s;
    serializeJson(d, s);
    r->send(200, "application/json", s);
  });
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/mask", [](AsyncWebServerRequest* r, JsonVariant& j) {
    mask::set_current(j);
    JsonDocument c;
    mask::current(c);
    String s;
    serializeJson(c, s);
    r->send(200, "application/json", s);
  }));
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/profiles", [](AsyncWebServerRequest* r, JsonVariant& j) {
    const char* op = j["op"] | "";
    bool ok = false;
    if (!strcmp(op, "save")) ok = mask::save_profile(j["profile"]);
    else if (!strcmp(op, "delete")) ok = mask::delete_profile(j["maker"] | "", j["model"] | "");
    if (!ok) return r->send(400, "application/json", "{\"error\":\"profile\"}");
    JsonDocument p;
    mask::profiles(p);
    String s;
    serializeJson(p, s);
    r->send(200, "application/json", s);
  }));
  // new mask data for a stored measurement: done in the main loop, which also writes the flash
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/editmask", [](AsyncWebServerRequest* r, JsonVariant& j) {
    if (!r->hasParam("id")) return r->send(400, "application/json", "{\"error\":\"id\"}");
    if (pico.busy()) return r->send(409, "application/json", "{\"error\":\"busy\"}");
    JsonDocument m;
    mask::sanitize(j, m);
    Action a{Action::EditMask};
    serializeJson(m, a.a);
    a.id = r->getParam("id")->value().toInt();
    enqueue(a);
    r->send(202, "application/json", "{}");
  }));

  ota::routes(server);
  mail::routes(server);
  roomlight::routes(server);
  server.serveStatic("/m/", store.files(), "/m/").setCacheControl("no-cache");
  // web UI from the firmware (embed_www.py), gzipped
  for (const WwwFile& f : WWW_FILES) {
    auto send = [&f](AsyncWebServerRequest* r) {
      AsyncWebServerResponse* res = r->beginResponse(200, f.type, f.data, f.len);
      res->addHeader("Content-Encoding", "gzip");
      res->addHeader("Cache-Control", "no-cache");
      r->send(res);
    };
    server.on(f.path, HTTP_GET, send);
    if (!strcmp(f.path, "/index.html")) server.on("/", HTTP_GET, send);
  }
  server.onNotFound([](AsyncWebServerRequest* r) { r->send(404, "text/plain", "Ni najdeno"); });
  server.begin();
}

void loop() {
  for (;;) {
    Action a;
    {
      std::lock_guard<std::mutex> l(mtx);
      if (queue_.empty()) break;
      a = queue_.front();
      queue_.pop_front();
    }
    switch (a.kind) {
      case Action::PicoCmd: pico_cmd(a.a); break;
      case Action::Delete: {
        std::vector<uint32_t> ids;
        for (int from = 0; from < (int)a.a.length();) {
          int comma = a.a.indexOf(',', from);
          if (comma < 0) comma = a.a.length();
          const long id = a.a.substring(from, comma).toInt();
          if (id > 0) ids.push_back((uint32_t)id);
          from = comma + 1;
        }
        const size_t n = ids.empty() ? 0 : store.remove(ids);
        broadcast(("{\"ev\":\"deleted\",\"n\":" + String((unsigned)n) + "}").c_str());
        break;
      }
      case Action::PicoReset: pico.reset(); break;
      case Action::Wifi: net::save(a.a, a.b); break;
      case Action::EditMask: {
        JsonDocument m;
        deserializeJson(m, a.a);
        const bool ok = store.update_mask(a.id, m.as<JsonVariantConst>(), ui::ts_limit());
        broadcast(("{\"ev\":\"mask_edited\",\"id\":" + String(a.id) + ",\"ok\":" + (ok ? "true" : "false") + "}").c_str());
        break;
      }
    }
  }
  ws.cleanupClients();
}

void broadcast(const char* line) {
  if (ws.count()) ws.textAll(line);
}
}  // namespace web
