#include "ota.h"
#include <AsyncJson.h>
#include <LittleFS.h>
#include <MD5Builder.h>
#include <Update.h>
#include <mbedtls/base64.h>
#include <algorithm>
#include <deque>
#include <mutex>
#include <vector>
#include "nextion.h"
#include "pico_link.h"
#include "ui.h"
#include "web.h"

namespace ota {
namespace {
std::mutex mtx;  // the web task fills the queues, the main loop empties them
uint32_t restart_at = 0;
bool esp_refused = false;  // an ESP32 image sent while the display or the Pico is being updated

void event(const String& json) { web::broadcast(json.c_str()); }

// ---------------------------------------------------------------- Pico
constexpr const char* PICO_FILE = "/pico.bin";  // where older firmware kept the image; removed at start
constexpr size_t PICO_CHUNK = 256;  // 344 base64 characters: fits the Pico's 512-byte line buffer
constexpr size_t PICO_MAX = 1024 * 1024;

enum class PicoState { Idle, Reset, Begin, Data, End, Reboot };
PicoState pstate = PicoState::Idle;
bool pico_pending = false;
// The uploaded image stays in PSRAM: the file system is kept nearly full by the measurements
// (store.cpp frees only what the next measurement needs), so a 110 KB image often did not fit there.
uint8_t* pbuf = nullptr;
size_t pbuf_cap = 0, pbuf_len = 0;
bool pupload_bad = false;
uint32_t psize = 0, poff = 0, pdeadline = 0;
String pmd5;

void pico_free() {
  free(pbuf);
  pbuf = nullptr;
  pbuf_cap = pbuf_len = 0;
}

void pico_fail(const String& why) {
  pico_free();
  pstate = PicoState::Idle;
  event("{\"ev\":\"pico_up\",\"error\":\"" + why + "\"}");
}

void pico_send_chunk() {
  uint8_t raw[PICO_CHUNK];
  const size_t n = poff < psize ? std::min(sizeof raw, (size_t)(psize - poff)) : 0;
  memcpy(raw, pbuf + poff, n);
  unsigned char b64[PICO_CHUNK / 3 * 4 + 8];
  size_t olen = 0;
  mbedtls_base64_encode(b64, sizeof b64 - 1, &olen, raw, n);
  b64[olen] = 0;
  const String cmd = "{\"cmd\":\"fw_data\",\"off\":" + String(poff) + ",\"d\":\"" + (const char*)b64 + "\"}";
  pico.send(cmd.c_str());
  pdeadline = millis() + 3000;
}

void pico_start() {
  if (pico.busy()) return pico_fail("Pico meri, poskusi pozneje");
  if (!pbuf || !pbuf_len) return pico_fail("datoteka ni prispela");
  psize = pbuf_len;
  MD5Builder md5;
  md5.begin();
  md5.add(pbuf, psize);
  md5.calculate();
  pmd5 = md5.toString();
  poff = 0;
  pico.reset();  // a clean start: an interrupted earlier transfer would block Update.begin() on the Pico
  pstate = PicoState::Reset;
  pdeadline = millis() + 5000;
  event("{\"ev\":\"pico_up\",\"off\":0,\"size\":" + String(psize) + "}");
}

// ---------------------------------------------------------------- Nextion
enum class NexState { Idle, Begin, Ready, Finish };
NexState nstate = NexState::Idle;
uint32_t nsize = 0, nbaud = 115200, nlast = 0;
bool nbegin_pending = false;
struct Chunk {
  uint32_t off = 0;
  std::vector<uint8_t> data;
};
std::deque<Chunk> nqueue;

void nex_send(const String& c) {  // past Nextion::cmd, which is paused during the upload
  Serial2.print(c);
  Serial2.write(0xFF);
  Serial2.write(0xFF);
  Serial2.write(0xFF);
}

bool nex_read(uint8_t* out, size_t n, uint32_t timeout_ms) {
  const uint32_t t0 = millis();
  size_t got = 0;
  while (got < n && millis() - t0 < timeout_ms) {
    if (Serial2.available()) out[got++] = (uint8_t)Serial2.read();
    else delay(1);
  }
  return got == n;
}

void nex_event(uint32_t next) {
  event("{\"ev\":\"nex_up\",\"next\":" + String(next) + ",\"size\":" + String(nsize) + "}");
}

void nex_fail(const String& why) {
  Serial2.updateBaudRate(115200);
  nstate = NexState::Idle;
  {
    std::lock_guard<std::mutex> l(mtx);
    nqueue.clear();
  }
  nex.pause(false);
  event("{\"ev\":\"nex_up\",\"error\":\"" + why + "\"}");
}

void nex_begin() {
  nex.pause(true);
  nex_send("sleep=0");
  nex_send("dim=100");
  delay(250);
  while (Serial2.available()) Serial2.read();
  nex_send("whmi-wris " + String(nsize) + "," + String(nbaud) + ",1");
  Serial2.flush();
  if (nbaud != 115200) Serial2.updateBaudRate(nbaud);
  uint8_t b = 0;
  if (!nex_read(&b, 1, 5000) || b != 0x05) return nex_fail("zaslon ni sprejel nalaganja");
  nstate = NexState::Ready;
  nlast = millis();
  nex_event(0);
}

void nex_chunk(const Chunk& c) {
  Serial2.write(c.data.data(), c.data.size());
  uint8_t b = 0;
  if (!nex_read(&b, 1, 5000)) return nex_fail("zaslon ne potrdi bloka");
  uint32_t next = c.off + c.data.size();
  if (b == 0x08) {  // the display wants the data from this offset on (it has the rest already)
    uint8_t o[4];
    if (!nex_read(o, 4, 5000)) return nex_fail("zaslon ni poslal odmika");
    const uint32_t off = o[0] | (o[1] << 8) | (o[2] << 16) | ((uint32_t)o[3] << 24);
    if (off) next = off;
  } else if (b != 0x05) {
    return nex_fail("napačna potrditev zaslona");
  }
  nlast = millis();
  if (next >= nsize) {
    nstate = NexState::Finish;
    event("{\"ev\":\"nex_up\",\"done\":true,\"next\":" + String(nsize) + ",\"size\":" + String(nsize) + "}");
    return;
  }
  nex_event(next);
}
}  // namespace

bool nextion_busy() { return nstate != NexState::Idle; }

bool on_pico_event(JsonDocument& ev) {
  if (pstate == PicoState::Idle) return false;
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "hello")) {  // also goes to the normal handlers
    if (pstate == PicoState::Reset) {
      pico.send(("{\"cmd\":\"fw_begin\",\"size\":" + String(psize) + "}").c_str());
      pstate = PicoState::Begin;
      pdeadline = millis() + 5000;
    } else if (pstate == PicoState::Reboot) {
      pstate = PicoState::Idle;
      event("{\"ev\":\"pico_up\",\"done\":true,\"fw\":\"" + String((const char*)(ev["fw"] | "")) + "\"}");
    }
    return false;
  }
  if (strcmp(e, "fw")) return false;
  if (ev["error"].is<const char*>()) {
    pico_fail(String("Pico: ") + (const char*)ev["error"]);
    return true;
  }
  if (ev["done"] | false) {  // the Pico restarts now; its OTA bootloader installs the new firmware
    pico_free();
    pstate = PicoState::Reboot;
    pdeadline = millis() + 20000;
    return true;
  }
  if (pstate == PicoState::Begin || pstate == PicoState::Data) {
    poff = ev["off"] | 0;
    if (poff >= psize) {
      pico.send(("{\"cmd\":\"fw_end\",\"md5\":\"" + pmd5 + "\"}").c_str());
      pstate = PicoState::End;
      pdeadline = millis() + 10000;
    } else {
      pstate = PicoState::Data;
      pico_send_chunk();
      if ((poff / PICO_CHUNK) % 16 == 0)
        event("{\"ev\":\"pico_up\",\"off\":" + String(poff) + ",\"size\":" + String(psize) + "}");
    }
  }
  return true;
}

void routes(AsyncWebServer& server) {
  // ESP32: straight into the inactive app partition
  server.on(
      "/api/ota/esp", HTTP_POST,
      [](AsyncWebServerRequest* r) {
        if (esp_refused) return r->send(409, "application/json", "{\"error\":\"busy\"}");
        const bool ok = !Update.hasError() && Update.isFinished();
        Serial.printf("OTA ESP32: %s\n", ok ? "OK, restart" : Update.errorString());
        r->send(ok ? 200 : 500, "application/json",
                ok ? String("{}") : "{\"error\":\"" + String(Update.errorString()) + "\"}");
        if (ok) restart_at = millis() + 1500;
      },
      [](AsyncWebServerRequest* r, const String&, size_t index, uint8_t* data, size_t len, bool final) {
        if (!index) {
          // the restart after this update would cut off a .tft or Pico transfer and leave that device without
          // working firmware (a display then needs its SD card), so the image is refused until they are done
          esp_refused = nstate != NexState::Idle || pstate != PicoState::Idle;
          if (esp_refused) {
            Serial.println("OTA ESP32: refused, the display or the Pico is being updated");
            return;
          }
          // an upload that broke off stays "running" and would make this begin() fail
          if (Update.isRunning()) Update.abort();
          if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) Serial.printf("OTA ESP32 begin: %s\n", Update.errorString());
          r->onDisconnect([] {
            if (Update.isRunning()) {
              Serial.printf("OTA ESP32: connection lost after %u B\n", (unsigned)Update.progress());
              Update.abort();
            }
          });
        }
        if (esp_refused) return;
        if (len && !Update.hasError()) Update.write(data, len);
        if (final && !Update.hasError()) Update.end(true);
      });

  // Pico: keep the image in PSRAM, the main loop sends it on
  if (LittleFS.exists(PICO_FILE)) LittleFS.remove(PICO_FILE);
  server.on(
      "/api/ota/pico", HTTP_POST,
      [](AsyncWebServerRequest* r) {
        if (pstate != PicoState::Idle) return r->send(409, "application/json", "{\"error\":\"busy\"}");
        if (pupload_bad || !pbuf_len) {
          pico_free();
          return r->send(400, "application/json", "{\"error\":\"upload\"}");
        }
        pico_pending = true;
        r->send(202, "application/json", "{}");
      },
      [](AsyncWebServerRequest* r, const String&, size_t index, uint8_t* data, size_t len, bool final) {
        if (!index) {
          pupload_bad = pstate != PicoState::Idle;  // a transfer is running: leave its image alone
          if (pupload_bad) return;
          pico_free();
          pbuf_cap = r->contentLength();  // multipart body: a little more than the file
          pupload_bad = !pbuf_cap || pbuf_cap > PICO_MAX || !(pbuf = (uint8_t*)ps_malloc(pbuf_cap));
          if (pupload_bad) Serial.printf("OTA Pico: no buffer for %u B\n", (unsigned)pbuf_cap);
        }
        if (pupload_bad || !pbuf) return;
        if (index + len > pbuf_cap) {
          pupload_bad = true;
          return;
        }
        memcpy(pbuf + index, data, len);
        if (final) pbuf_len = index + len;
      });

  // Nextion: begin, then one block per request; the answer comes over the web socket
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/nex/begin", [](AsyncWebServerRequest* r, JsonVariant& j) {
    if (nstate != NexState::Idle) return r->send(409, "application/json", "{\"error\":\"busy\"}");
    nsize = j["size"] | 0;
    nbaud = j["baud"] | 115200;
    if (nsize < 4096) return r->send(400, "application/json", "{\"error\":\"size\"}");
    {
      std::lock_guard<std::mutex> l(mtx);
      nqueue.clear();
    }
    nstate = NexState::Begin;
    nbegin_pending = true;
    r->send(202, "application/json", "{}");
  }));
  server.on(
      "/api/nex/chunk", HTTP_POST, [](AsyncWebServerRequest* r) { r->send(202, "application/json", "{}"); }, nullptr,
      [](AsyncWebServerRequest* r, uint8_t* data, size_t len, size_t index, size_t total) {
        static Chunk c;
        if (!index) {
          c.off = r->hasParam("off") ? (uint32_t)r->getParam("off")->value().toInt() : 0;
          c.data.clear();
          c.data.reserve(total);
        }
        c.data.insert(c.data.end(), data, data + len);
        if (index + len == total) {
          std::lock_guard<std::mutex> l(mtx);
          nqueue.push_back(std::move(c));
          c = Chunk();
        }
      });
}

void loop() {
  if (restart_at && (int32_t)(millis() - restart_at) >= 0) ESP.restart();

  if (pico_pending) {
    pico_pending = false;
    pico_start();
  }
  if (pstate != PicoState::Idle && (int32_t)(millis() - pdeadline) > 0) pico_fail("Pico se ne odziva");

  if (nbegin_pending) {
    nbegin_pending = false;
    nex_begin();
  }
  if (nstate == NexState::Ready) {
    Chunk c;
    bool have = false;
    {
      std::lock_guard<std::mutex> l(mtx);
      if (!nqueue.empty()) {
        c = std::move(nqueue.front());
        nqueue.pop_front();
        have = true;
      }
    }
    if (have) nex_chunk(c);
    else if (millis() - nlast > 30000) nex_fail("prenos prekinjen");
  } else if (nstate == NexState::Finish && millis() - nlast > 5000) {  // the display restarts with the new file
    Serial2.updateBaudRate(115200);
    nstate = NexState::Idle;
    nex.pause(false);
    ui::refresh();
  }
}
}  // namespace ota
