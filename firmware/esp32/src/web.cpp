#include "web.h"
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <deque>
#include <mutex>
#include <sys/time.h>
#include "ambient.h"
#include "net.h"
#include "ota.h"
#include "pico_link.h"
#include "store.h"
#include "www_files.h"

namespace web {
namespace {
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Requests arrive in the async_tcp task; everything that touches the Pico link or the file system
// is queued and executed in the main loop.
struct Action {
  enum Kind { PicoCmd, Delete, PicoReset, Wifi } kind;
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
  d["fs"]["used"] = LittleFS.usedBytes();
  d["fs"]["total"] = LittleFS.totalBytes();
  d["time"] = (uint32_t)time(nullptr);
  String s;
  serializeJson(d, s);
  return s;
}

bool allowed(const char* cmd) {
  static const char* const ok[] = {"darken", "open", "threshold", "light", "calibrate", "abort",
                                   "status", "ping", "get_config", "bootsel"};
  for (auto c : ok)
    if (!strcmp(cmd, c)) return true;
  return false;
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
    if (pico.busy() && strcmp(cmd, "abort") && strcmp(cmd, "status") && strcmp(cmd, "ping"))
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
  server.on("/api/m", HTTP_DELETE, [](AsyncWebServerRequest* r) {
    if (!r->hasParam("id")) return r->send(400);
    Action a{Action::Delete};
    a.id = r->getParam("id")->value().toInt();
    enqueue(a);
    r->send(202, "application/json", "{}");
  });
  server.on("/api/pico_reset", HTTP_POST, [](AsyncWebServerRequest* r) {
    enqueue({Action::PicoReset});
    r->send(202, "application/json", "{}");
  });

  ota::routes(server);
  server.serveStatic("/m/", LittleFS, "/m/").setCacheControl("no-cache");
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
      case Action::PicoCmd: pico.send(a.a.c_str()); break;
      case Action::Delete: store.remove(a.id); break;
      case Action::PicoReset: pico.reset(); break;
      case Action::Wifi: net::save(a.a, a.b); break;
    }
  }
  ws.cleanupClients();
}

void broadcast(const char* line) {
  if (ws.count()) ws.textAll(line);
}
}  // namespace web
