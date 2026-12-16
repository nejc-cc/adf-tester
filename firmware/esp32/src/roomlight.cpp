#include "roomlight.h"
#include <AsyncJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <mbedtls/x509_crt.h>
#include <atomic>
#include <mutex>
#include <vector>
#include "mail.h"
#include "mail_ca.h"
#include "pico_link.h"
#include "ui.h"
#include "web.h"

namespace roomlight {
namespace {
constexpr uint32_t RTC_MAGIC = 0x4C55434F;  // "LUCO": the tester switched the light off and has not switched it on
RTC_NOINIT_ATTR uint32_t rtc_off;           // survives a restart (OTA, crash), not a power cut
constexpr uint32_t START_GRACE_MS = 3000;   // after sending, the Pico has this long to report that it uses the sensor

struct Cfg {
  bool en = false;
  String url, token, entity;
  String ca;                // PEM: the CA of a Home Assistant with its own certificate (https), next to the public roots
  uint16_t wait_ms = 1000;  // after Home Assistant reports "off" (the lamp may fade out)
  uint16_t back_s = 5;      // without a new measurement before the light goes on again
};
Cfg cfg;          // changed by the main loop only, between jobs
std::mutex mtx;   // cfg, incoming, the check result and last_err (the web task reads them)
Cfg incoming;     // from the web page, applied by the main loop between jobs
bool incoming_set = false;
std::atomic<bool> check_req{false};
struct Msg {      // a message for the web page and the display, in both languages
  String sl, en;
};
Msg check_txt, last_err;
String loaded, ca_info;
bool check_ok = false;
uint32_t check_time = 0;

// the background task: a request to Home Assistant can take seconds, the main loop must not wait for it
enum Job : uint8_t { J_PREPARE, J_RESTORE, J_CHECK };
enum Phase : uint8_t { IDLE, RUNNING, DONE };
std::atomic<uint8_t> phase{IDLE};
Job job = J_CHECK;
Cfg job_cfg;
TaskHandle_t task_h = nullptr;
bool r_ok = false, r_turned_off = false;  // results, read by the main loop once phase is DONE
String r_state;
Msg r_msg;
String r_tls;  // mbedTLS error of the last failed https request

// main loop
String pending;  // a measurement waiting for darkness
std::atomic<bool> waiting_flag{false};
bool measuring = false;  // sent to the Pico and not finished yet
uint32_t sent_at = 0, restore_at = 0;
uint8_t restore_tries = 0;
bool we_off = false;  // the tester switched the light off
std::atomic<bool> we_off_flag{false};
const char* last_prep = nullptr;  // for meta(): off / was_off / error
uint32_t last_prep_ms = 0;
int8_t btn_ext_sent = -1;  // what the Pico was told about START (-1: nothing since it started)

// "192.168.3.10:8123/" -> "http://192.168.3.10:8123"
String norm_url(String v) {
  v.trim();
  while (v.endsWith("/")) v.remove(v.length() - 1);
  if (v.length() && v.indexOf("://") < 0) v = "http://" + v;
  return v;
}

// "Moj domači CA, velja do 1. 1. 2036" (first certificate of the PEM), or "" if it is not a certificate
String describe_ca(const String& pem) {
  if (pem.isEmpty()) return "";
  mbedtls_x509_crt crt;
  mbedtls_x509_crt_init(&crt);
  String out;
  if (mbedtls_x509_crt_parse(&crt, (const unsigned char*)pem.c_str(), pem.length() + 1) == 0) {
    char dn[160];
    String name = mbedtls_x509_dn_gets(dn, sizeof dn, &crt.subject) > 0 ? dn : "?";
    const int cn = name.indexOf("CN=");
    if (cn >= 0) {
      name = name.substring(cn + 3);
      const int end = name.indexOf(", ");
      if (end >= 0) name = name.substring(0, end);
    }
    const auto& v = crt.valid_to;
    out = name + ", velja do " + v.day + ". " + v.mon + ". " + v.year;
    if (crt.next) out += " (in drugi)";
  }
  mbedtls_x509_crt_free(&crt);
  return out;
}

bool configured(const Cfg& c) { return c.url.length() && c.token.length() && c.entity.indexOf('.') > 0; }
bool active() { return cfg.en && configured(cfg); }

// ------------------------------------------------------------------ Home Assistant REST API (background task)
// HTTP status, or a negative HTTPClient error; *state gets the entity's state from GET /api/states/<entity>
int ha(const Cfg& c, bool post, const String& path, String* state) {
  NetworkClient plain;
  NetworkClientSecure tls;
  const bool https = c.url.startsWith("https://");
  String roots = MAIL_ROOT_CA;  // Let's Encrypt (ISRG Root X1) and DigiCert roots, plus the CA from the web page
  if (c.ca.length()) {
    roots += '\n';
    roots += c.ca;
  }
  if (https) {
    tls.setCACert(roots.c_str());
    tls.setHandshakeTimeout(8);
  }
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  if (!http.begin(https ? static_cast<NetworkClient&>(tls) : plain, c.url + path)) return -1;
  http.addHeader("Authorization", "Bearer " + c.token);
  int code;
  r_tls = "";
  if (post) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST("{\"entity_id\":\"" + c.entity + "\"}");
  } else {
    code = http.GET();
  }
  if (code < 0 && https) {
    char e[100] = "";
    const int le = tls.lastError(e, sizeof e);
    if (le) r_tls = le == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED ? "verify" : String(e) + " (-0x" + String(-le, HEX) + ")";
  }
  if (code == 200 && state) {
    JsonDocument filter;
    filter["state"] = true;
    JsonDocument d;
    if (!deserializeJson(d, http.getString(), DeserializationOption::Filter(filter)))
      *state = (const char*)(d["state"] | "");
  }
  http.end();
  return code;
}

Msg why(int code, const Cfg& c) {
  if (code == 401) return {"Home Assistant ne sprejme žetona (401)", "Home Assistant rejects the token (401)"};
  if (code == 404) return {"Home Assistant ne pozna " + c.entity, "Home Assistant does not know " + c.entity};
  if (code < 0 && r_tls == "verify")
    return c.ca.length() ? Msg{"certifikat Home Assistanta ni podpisan s tem CA ali se ne ujema z naslovom",
                               "the Home Assistant certificate is not signed by this CA or does not match the address"}
                         : Msg{"certifikat Home Assistanta ni preverjen (naloži certifikat CA)",
                               "the Home Assistant certificate is not verified (upload the CA certificate)"};
  if (code < 0 && r_tls.length())
    return {"Home Assistant ne odgovori (TLS: " + r_tls + ")", "no answer from Home Assistant (TLS: " + r_tls + ")"};
  if (code < 0) return {"Home Assistant ne odgovori", "no answer from Home Assistant"};
  const String h = "Home Assistant: HTTP " + String(code);
  return {h, h};
}

void run_job() {
  const Cfg& c = job_cfg;
  const String domain = c.entity.substring(0, c.entity.indexOf('.'));  // light, switch, ...
  const String state_path = "/api/states/" + c.entity;
  r_ok = r_turned_off = false;
  r_state = "";
  r_msg = Msg();
  if (!configured(c)) {
    r_msg = {"ni nastavljeno (naslov, žeton, ime luči)", "not set up (address, token, light name)"};
    return;
  }
  if (job == J_RESTORE) {
    const int code = ha(c, true, "/api/services/" + domain + "/turn_on", nullptr);
    r_ok = code == 200;
    if (!r_ok) r_msg = why(code, c);
    return;
  }
  String st;
  int code = ha(c, false, state_path, &st);
  if (code != 200) {
    r_msg = why(code, c);
    return;
  }
  r_state = st;
  if (job == J_CHECK || st == "off") {  // the check only reads; a dark room needs nothing
    r_ok = true;
    return;
  }
  if (st != "on") {  // unavailable, unknown
    r_msg = {"luč je v stanju \"" + st + "\"", "the light is in state \"" + st + "\""};
    return;
  }
  code = ha(c, true, "/api/services/" + domain + "/turn_off", nullptr);
  if (code != 200) {
    r_msg = why(code, c);
    return;
  }
  r_turned_off = true;
  for (const uint32_t t0 = millis(); st != "off" && millis() - t0 < 4000;) {  // until Home Assistant reports it
    delay(250);
    if (ha(c, false, state_path, &st) != 200) st = "";
  }
  if (st != "off") {
    r_msg = {"Home Assistant ne javi, da je luč ugasnjena", "Home Assistant does not report the light off"};
    return;
  }
  delay(c.wait_ms);
  r_ok = true;
}

void task(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    run_job();
    phase = DONE;
  }
}

// ------------------------------------------------------------------ main loop
// to the web page (msg, msg_en: the page picks by its language) and to the display (in its language)
void notify(const char* state, const String& msg = String(), const String& msg_en = String()) {
  JsonDocument d;
  d["ev"] = "roomlight";
  d["state"] = state;
  if (msg.length()) {
    d["msg"] = msg;
    d["msg_en"] = msg_en;
  }
  String s;
  serializeJson(d, s);
  web::broadcast(s.c_str());
  if (msg.length()) ui::notice(msg, msg_en);
}

void run(Job j) {
  {
    std::lock_guard<std::mutex> l(mtx);
    job_cfg = cfg;
  }
  job = j;
  phase = RUNNING;
  xTaskNotifyGive(task_h);
}

void set_off(bool off) {
  we_off = off;
  we_off_flag = off;
  rtc_off = off ? RTC_MAGIC : 0;
}

void schedule_restore() { restore_at = (millis() + cfg.back_s * 1000UL) | 1; }

void prepared() {
  if (r_turned_off) set_off(true);
  last_prep = !r_ok ? "error" : we_off ? "off" : "was_off";
  last_prep_ms = millis();
  if (!r_ok) {
    {
      std::lock_guard<std::mutex> l(mtx);
      last_err = r_msg;
    }
    notify("error", "Luč ni ugasnjena: " + r_msg.sl, "Light not off: " + r_msg.en);
  }
  if (pending.length() && !pico.busy()) {
    pico.send(pending.c_str());
    measuring = true;
    sent_at = millis();
  } else {
    if (pending.length()) notify("cancel", "Meritev že poteka", "A test is already running");
    schedule_restore();  // cancelled or not sent: the light must not stay off
  }
  pending = "";
  waiting_flag = false;
}

void restored() {
  if (r_ok) {
    set_off(false);
    restore_tries = 0;
    notify("on");
  } else if (++restore_tries < 6) {
    restore_at = (millis() + 10000) | 1;  // try again
  } else {
    restore_tries = 0;
    {
      std::lock_guard<std::mutex> l(mtx);
      last_err = r_msg;
    }
    notify("error", "Luči ni bilo mogoče prižgati: " + r_msg.sl, "Light not back on: " + r_msg.en);
  }
}

void save() {
  Preferences p;
  p.begin("ha", false);
  p.putBool("en", cfg.en);
  p.putString("url", cfg.url);
  p.putString("token", cfg.token);
  p.putString("ent", cfg.entity);
  if (p.getString("ca", "") != cfg.ca) p.putString("ca", cfg.ca);
  p.putUShort("wait", cfg.wait_ms);
  p.putUShort("back", cfg.back_s);
  p.end();
}

void load() {
  Preferences p;
  p.begin("ha", true);
  auto get = [&](const char* k) { return p.isKey(k) ? p.getString(k, "") : String(); };
  cfg.en = p.getBool("en", false);
  cfg.url = get("url");
  cfg.token = get("token");
  cfg.entity = get("ent");
  cfg.ca = get("ca");
  ca_info = describe_ca(cfg.ca);
  cfg.wait_ms = p.getUShort("wait", 1000);
  cfg.back_s = p.getUShort("back", 5);
  p.end();
}

// ha.txt: key=value lines (url, token, entity); keys that are missing keep their stored value
void apply_file(const std::vector<String>& lines) {
  Preferences p;
  p.begin("ha", false);
  String got;
  for (const String& l : lines) {
    const int eq = l.indexOf('=');
    if (eq < 1) continue;
    String k = l.substring(0, eq), v = l.substring(eq + 1);
    k.trim();
    k.toLowerCase();
    v.trim();
    const char* key = k == "url" || k == "host" || k == "server" || k == "naslov" ? "url"
                      : k == "token" || k == "zeton" || k == "žeton" ? "token"
                      : k == "entity" || k == "entity_id" || k == "luc" || k == "luč" ? "ent"
                                                                                       : nullptr;
    if (!key || !v.length()) continue;
    if (!strcmp(key, "url")) v = norm_url(v);
    p.putString(key, v);
    got += String(got.length() ? ", " : "") + (strcmp(key, "ent") ? key : "entity");
  }
  p.end();
  loaded = "ha.txt (" + (got.length() ? got : String("brez veljavnih vrstic")) + ")";
}

String status_json() {
  JsonDocument d;
  {
    std::lock_guard<std::mutex> l(mtx);
    d["en"] = cfg.en;
    d["entity"] = cfg.entity;
    d["wait_ms"] = cfg.wait_ms;
    d["back_s"] = cfg.back_s;
    d["url"] = cfg.url;
    d["token"] = cfg.token.length() > 0;  // never the token itself
    if (loaded.length()) d["loaded"] = loaded;
    if (ca_info.length()) d["ca"] = ca_info;
    if (last_err.sl.length()) {
      d["err"] = last_err.sl;
      d["err_en"] = last_err.en;
    }
    if (check_time) {
      d["check"]["ok"] = check_ok;
      d["check"]["txt"] = check_txt.sl;
      d["check"]["txt_en"] = check_txt.en;
      d["check"]["time"] = check_time;
    }
  }
  d["off"] = we_off_flag.load();
  d["waiting"] = waiting_flag.load();
  String s;
  serializeJson(d, s);
  return s;
}
}  // namespace

void begin() {
  std::vector<String> lines;
  if (mail::take_card_file("ha.txt", lines)) apply_file(lines);  // also "ha.txt.txt" (hidden extensions)
  load();
  if (rtc_off == RTC_MAGIC) {  // restarted while the light was off: switch it on once WiFi is up
    set_off(true);
    restore_at = (millis() + 15000) | 1;
  } else {
    rtc_off = 0;
  }
  if (loaded.length()) Serial.println("roomlight: from the card: " + loaded);
  xTaskCreatePinnedToCore(task, "roomlight", 12288, nullptr, 1, &task_h, 0);
}

void routes(AsyncWebServer& server) {
  server.on("/api/roomlight", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "application/json", status_json()); });
  // {"en","url","token","entity","wait_ms","back_s"} saves (an empty or missing token keeps the stored one);
  // {"ca":"<PEM>"} sets the CA for https with an own certificate ("" removes it);
  // {"check":true} reads the light's state from Home Assistant
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/roomlight", [](AsyncWebServerRequest* r, JsonVariant& j) {
    if (j["check"] | false) {
      check_req = true;
      return r->send(202, "application/json", "{}");
    }
    if (j["ca"].is<const char*>()) {  // the CA certificate (PEM, public); "" removes it
      String pem = (const char*)j["ca"];
      pem.trim();
      if (pem.indexOf("PRIVATE KEY") >= 0) return r->send(400, "application/json", "{\"error\":\"key\"}");
      if (pem.length() && (pem.length() > 3900 || describe_ca(pem).isEmpty()))
        return r->send(400, "application/json", "{\"error\":\"ca\"}");
      std::lock_guard<std::mutex> l(mtx);
      Cfg c = incoming_set ? incoming : cfg;
      c.ca = pem;
      incoming = c;
      incoming_set = true;
      return r->send(202, "application/json", "{}");
    }
    if (!j["en"].is<bool>()) return r->send(400, "application/json", "{\"error\":\"value\"}");
    String url, token;
    const bool has_url = j["url"].is<const char*>();
    if (has_url) {
      url = norm_url((const char*)j["url"]);
      if (url.length() > 200 || url.indexOf(' ') >= 0 || !(url.isEmpty() || url.startsWith("http://") || url.startsWith("https://")))
        return r->send(400, "application/json", "{\"error\":\"url\"}");
    }
    if (j["token"].is<const char*>()) {  // empty: keep the stored one
      token = (const char*)j["token"];
      token.trim();
      if (token.startsWith("Bearer ")) token = token.substring(7);
      bool bad = token.length() > 512;
      for (unsigned i = 0; i < token.length(); i++) bad |= (uint8_t)token[i] <= ' ' || (uint8_t)token[i] > '~';
      if (bad) return r->send(400, "application/json", "{\"error\":\"token\"}");
    }
    std::lock_guard<std::mutex> l(mtx);
    Cfg c = incoming_set ? incoming : cfg;
    c.en = j["en"];
    if (has_url) c.url = url;
    if (token.length()) c.token = token;
    if (j["entity"].is<const char*>()) {
      c.entity = (const char*)j["entity"];
      c.entity.trim();
    }
    if (j["wait_ms"].is<int>()) c.wait_ms = constrain(j["wait_ms"].as<int>(), 0, 10000);
    if (j["back_s"].is<int>()) c.back_s = constrain(j["back_s"].as<int>(), 0, 3600);
    incoming = c;
    incoming_set = true;
    r->send(202, "application/json", "{}");
  }));
}

void loop() {
  if (phase == DONE) {
    phase = IDLE;
    if (job == J_PREPARE) prepared();
    else if (job == J_RESTORE) restored();
    else {
      std::lock_guard<std::mutex> l(mtx);
      check_ok = r_ok;
      check_txt = r_ok ? Msg{r_state, r_state} : r_msg;
      check_time = time(nullptr) | 1;
    }
  }
  if (phase == IDLE) {  // settings from the web page
    std::lock_guard<std::mutex> l(mtx);
    if (incoming_set) {
      incoming_set = false;
      cfg.en = incoming.en;
      cfg.url = incoming.url;
      cfg.token = incoming.token;
      cfg.entity = incoming.entity;
      if (cfg.ca != incoming.ca) {
        cfg.ca = incoming.ca;
        ca_info = describe_ca(cfg.ca);
      }
      cfg.wait_ms = incoming.wait_ms;
      cfg.back_s = incoming.back_s;
      save();
    }
  }
  // tell the Pico whether START waits for us (again after each Pico start), never during a measurement
  const int8_t want = active() ? 1 : 0;
  if (want != btn_ext_sent && !pico.busy()) {
    pico.send(want ? "{\"cmd\":\"btn_ext\",\"on\":true}" : "{\"cmd\":\"btn_ext\",\"on\":false}");
    btn_ext_sent = want;
  }
  // the measurement has ended (or never started): the light goes on again back_s later, unless another one comes.
  // READY low also covers light and calibrate (no busy/done); a READY stuck low must not keep the room dark.
  const uint32_t since = millis() - sent_at;
  if (measuring && since > START_GRACE_MS && !pico.busy() && (pico.ready() || since > 120000)) {
    measuring = false;
    schedule_restore();
  }
  if (phase != IDLE) return;
  if (pending.length()) {
    run(J_PREPARE);
  } else if (restore_at && (int32_t)(millis() - restore_at) >= 0 && !measuring) {
    restore_at = 0;
    if (we_off) run(J_RESTORE);
  } else if (check_req) {
    check_req = false;
    run(J_CHECK);
  }
}

bool start(const String& cmd) {
  if (!active() && !pending.length()) {
    pico.send(cmd.c_str());
    return true;
  }
  if (pending.length() || measuring) return false;
  restore_at = 0;  // a series of measurements: it stays dark
  pending = cmd;
  waiting_flag = true;
  notify("wait", "Ugašam luč v prostoru ...", "Switching the room light off ...");
  return true;
}

void cancel() {
  if (!pending.length()) return;
  pending = "";  // a running preparation finishes; prepared() then only schedules the light back on
  waiting_flag = false;
  notify("cancel");
}

bool waiting() { return waiting_flag; }

void on_pico_event(JsonDocument& ev) {
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "hello") || !strcmp(e, "pong")) {
    btn_ext_sent = -1;  // a Pico start forgets btn_ext
  } else if (!strcmp(e, "button") && (ev["ext"] | false)) {  // START: the Pico waits for us
    pico.send("{\"cmd\":\"button_ack\"}");
    const String act = ev["act"] | "darken";
    if (act != "darken" && act != "open" && act != "cycle" && act != "threshold") return;
    if (!start("{\"cmd\":\"" + act + "\"}")) ui::notice("Meritev že poteka", "A test is already running");
  }
}

void meta(JsonDocument& d) {
  if (last_prep && millis() - last_prep_ms < 15000) d["room_light"] = last_prep;
  last_prep = nullptr;
}
}  // namespace roomlight
