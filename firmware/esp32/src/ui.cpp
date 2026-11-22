#include "ui.h"
#include <Preferences.h>
#include <memory>
#include <time.h>
#include "ambient.h"
#include "mask.h"
#include "net.h"
#include "nextion.h"
#include "pico_link.h"
#include "store.h"
#include "web.h"

namespace ui {
namespace {
// LIVE is not a measurement: Meri starts the live sensor view (and then fires an IR flash), touching the graph
// switches the white LED, changing the mode stops it.
enum Mode : uint8_t { DARKEN, OPEN, CYCLE, THRESH, LIVE, N_MODES };
const char* const MODE_NAME[] = {"Zatemnitev", "Odpiranje", "Zatemnitev + odpiranje", "Prag občutljivosti",
                                 "Senzor v živo"};
const char* const MODE_CMD[] = {"darken", "open", "cycle", "threshold", "live"};

// pages and pictures as in firmware/nextion/komponente.md
enum Page : uint8_t { P_MAIN = 0, P_SETTINGS = 1, P_NUMPAD = 2, P_WIFI = 3, P_HISTORY = 4, P_MASK = 5, P_PROFILES = 6 };
enum Pic : uint8_t { IC_WIFI = 10, IC_AP, IC_WIFIOFF, IC_PICO, IC_PICOOFF, IC_OK, IC_FAIL };
constexpr int HISTORY_ROWS = 5;

Mode mode = DARKEN;
bool had_error = false;
uint32_t next_temp = 0;
float ntc_c = NAN;
JsonDocument last;                  // result on the main page: the latest one or one picked from the history
bool have_last = false;
bool full_view = false;             // graph: the transition, or the whole capture (touch on the graph)
uint32_t limit_us = 0;              // t_s limit for the verdict, 0 = no verdict
String idle_text = "Pripravljen";   // tStat while nothing runs (holds the verdict of the shown result)
int icon_wifi = -1, icon_pico = -1; // pictures the main page shows now
uint32_t hist_ids[HISTORY_ROWS] = {};
float iopen_na = NAN;               // calibration (photocurrent without a filter) from the Pico's status

// live view started from this display
bool live_on = false, live_led = true;
uint32_t live_keep_at = 0, live_text_at = 0;
int live_x = -1, live_y = -1;

// graph area (main page): x 0..479, y 120..319; the axis name ("DIN"/"OD") sits at y 122, above the top grid label
constexpr int GX0 = 44, GX1 = 474, GY0 = 146, GY1 = 296;

String fmt(float v, int dec, const char* unit = "") {
  if (!isfinite(v)) return "–";
  String s = String(v, dec);
  s.replace('.', ',');
  return s + unit;
}

String fmt_pm(JsonVariantConst arr, int dec, const char* unit) {  // [mean, std, n]
  const float m = arr[0] | NAN, sd = arr[1] | NAN;
  const int n = arr[2] | 0;
  if (n > 1 && isfinite(sd)) return fmt(m, dec) + " ± " + fmt(sd, dec) + unit;
  return fmt(m, dec, unit);
}

void status(const String& s) {
  if (nex.current_page() == P_MAIN) nex.text("tStat", s);
}
void show_mode() { nex.text("tMode", MODE_NAME[mode]); }

// Pico errors whose message is wider than tStat (292 px, font 1); the web page shows the full message
const char* short_error(const char* code) {
  static const struct { const char* code; const char* text; } T[] = {
      {"ambient", "Svetloba okolice: pokrij s krpo."},
      {"too_bright", "Preveč svetlobe: zmanjšaj tok (RV1)."},
      {"too_dark", "Premalo svetlobe: maska temna ali LED?"},
      {"no_dark", "Maska ni zatemnila: preveri IR."},
      {"no_dark_some", "Maska ni zatemnila v vseh ponovitvah."},
      {"no_reopen", "Maska se ni odprla v 5 s: zakasnitev?"},
      {"hold_open", "Maska se je med držanjem odprla."},
      {"no_open_some", "Maska se ni odprla v času zajema."},
  };
  for (const auto& t : T)
    if (!strcmp(code, t.code)) return t.text;
  return nullptr;
}

void send_cmd(const char* c) { pico.send((String("{\"cmd\":\"") + c + "\"}").c_str()); }

void xstr(int x, int y, int w, const String& s, uint16_t col, int align = 1) {
  nex.cmd("xstr " + String(x) + "," + String(y) + "," + String(w) + ",16,1," + String(col) + ",0," + String(align) +
          ",1,3,\"" + s + "\"");
}

// the selected mask (for the next test) in the graph header, between "DIN" and "prehod"; not in the live view
uint32_t mask_head_shown = 0;  // mask::version() the main page shows
void draw_mask_head() {
  mask_head_shown = mask::version();
  if (mode == LIVE) return;
  JsonDocument m;
  mask::current(m);
  String name = String((const char*)(m["maker"] | "")) + " " + (const char*)(m["model"] | "");
  name.trim();
  nex.cmd("fill 64,120,286,20,0");
  xstr(64, 122, 286, name.length() ? name : String("brez maske"), name.length() ? 63423 : nexcol::GRAY, 1);
}

void clear_graph() {
  nex.cmd("fill 0,120,480,200,0");
  draw_mask_head();
}

// Plot optical density log10(1/r) of the stored curve; DIN axis when calibrated.
void draw_graph(float t_min, float t_max, float din_l, const float* marks, int n_marks, bool ms_axis) {
  clear_graph();
  const auto& pts = store.curve;
  if (pts.size() < 2 || !(t_max > t_min)) return;
  float od_max = 0.5f;
  for (const auto& p : pts) {
    const float t = p.t10 * 0.1f;
    if (t < t_min || t > t_max || p.ppb <= 0) continue;
    od_max = fmaxf(od_max, log10f(1e9f / (float)p.ppb));
  }
  od_max = ceilf(od_max + 0.2f);
  const float od_min = -0.2f;
  auto X = [&](float t) { return GX0 + (int)lroundf((t - t_min) / (t_max - t_min) * (GX1 - GX0)); };
  auto Y = [&](float od) { return GY1 - (int)lroundf((od - od_min) / (od_max - od_min) * (GY1 - GY0)); };

  // grid and labels: y in whole OD steps (DIN steps of 7/3 when calibrated)
  for (int od = 0; od <= (int)od_max; od++) {
    const int y = Y((float)od);
    nex.cmd("line " + String(GX0) + "," + String(y) + "," + String(GX1) + "," + String(y) + "," + String(nexcol::DARK));
    const String lab = isfinite(din_l) ? fmt(din_l + 7.0f / 3.0f * od, 1) : String(od);
    xstr(0, y - 8, GX0 - 4, lab, nexcol::GRAY, 2);
  }
  for (int i = 0; i <= 4; i++) {
    const float t = t_min + (t_max - t_min) * i / 4.0f;
    const int x = X(t);
    nex.cmd("line " + String(x) + "," + String(GY0) + "," + String(x) + "," + String(GY1) + "," + String(nexcol::DARK));
    const String lab = ms_axis ? fmt(t / 1000.0f, 0, " ms") : fmt(t, 0, " µs");
    xstr(constrain(x - 40, 0, 400), GY1 + 4, 80, lab, nexcol::GRAY, 1);
  }
  xstr(0, 122, 60, isfinite(din_l) ? "DIN" : "OD", nexcol::GRAY, 0);
  xstr(GX1 - 120, 122, 120, full_view ? "cel zajem" : "prehod", nexcol::GRAY, 2);
  for (int i = 0; i < n_marks; i++) {
    if (!isfinite(marks[i]) || marks[i] < t_min || marks[i] > t_max) continue;
    const int x = X(marks[i]);
    nex.cmd("line " + String(x) + "," + String(GY0) + "," + String(x) + "," + String(GY1) + "," + String(nexcol::CYAN));
  }

  // curve: mean per pixel column
  const int cols = GX1 - GX0 + 1;
  std::unique_ptr<float[]> sum(new float[cols]());
  std::unique_ptr<uint16_t[]> cnt(new uint16_t[cols]());
  for (const auto& p : pts) {
    const float t = p.t10 * 0.1f;
    if (t < t_min || t > t_max) continue;
    const float r = p.ppb > 0 ? p.ppb * 1e-9f : 1e-7f;
    const int c = X(t) - GX0;
    if (c < 0 || c >= cols) continue;
    sum[c] += log10f(1.0f / r);
    cnt[c]++;
  }
  int px = -1, py = 0;
  for (int c = 0; c < cols; c++) {
    if (!cnt[c]) continue;
    const int y = constrain(Y(sum[c] / cnt[c]), GY0, GY1);
    const int x = GX0 + c;
    if (px >= 0)
      nex.cmd("line " + String(px) + "," + String(py) + "," + String(x) + "," + String(y) + "," + String(nexcol::YELLOW));
    px = x;
    py = y;
  }
}

// whole time span of the stored curve
bool curve_span(float& t0, float& t1) {
  t0 = INFINITY;
  t1 = -INFINITY;
  for (const auto& p : store.curve) {
    t0 = fminf(t0, p.t10 * 0.1f);
    t1 = fmaxf(t1, p.t10 * 0.1f);
  }
  return t1 > t0;
}

void draw_result_graph(JsonDocument& r) {
  const char* type = r["type"] | "";
  float t0, t1;
  if (!strcmp(type, "darken") || !strcmp(type, "cycle")) {  // the combined test: its darkening
    const float t3 = r["stats"]["t3x"][0] | NAN;
    const float marks[] = {0.0f, t3};
    if (full_view && curve_span(t0, t1)) {
      draw_graph(t0, t1, r["din_l"] | NAN, marks, 2, t1 - t0 > 5000.0f);
    } else {
      const float t_max = isfinite(t3) ? fmaxf(60.0f, 3.0f * t3) : 3000.0f;
      draw_graph(-0.1f * t_max, t_max, r["din_l"] | NAN, marks, 2, false);
    }
  } else if (!strcmp(type, "open")) {
    const float t90 = r["t_open90"] | NAN;
    const float marks[] = {0.0f, r["t_open50"] | NAN, t90};
    if (!full_view && isfinite(t90) && t90 > 0) {
      const float t_max = 1.5f * t90;
      draw_graph(-0.1f * t_max, t_max, NAN, marks, 3, t_max > 5000.0f);
    } else if (curve_span(t0, t1)) {
      draw_graph(fmaxf(t0, -100000.0f), t1, NAN, marks, 3, true);
    }
  } else {
    clear_graph();
  }
}

String fmt_shade(float s) { return fmt(s, fmodf(s, 1.0f) != 0.0f ? 1 : 0); }

// green / red mark next to t_s from the evaluation the ESP32 added (t_s limit, set shade ± 0.5);
// the explanation goes to tStat
void show_verdict(JsonDocument& r) {
  JsonVariantConst ev = r["eval"];
  const bool has_ts = !ev["ts_ok"].isNull(), has_shade = !ev["shade_ok"].isNull();
  const char* type = r["type"] | "";
  if ((strcmp(type, "darken") && strcmp(type, "cycle")) || (!has_ts && !has_shade)) {
    nex.cmd("vis pVerdict,0");
    idle_text = "Pripravljen";
    return;
  }
  const bool ts_ok = ev["ts_ok"] | true, shade_ok = ev["shade_ok"] | true;
  const uint32_t ts_max = ev["ts_max"] | 0;
  const float set = ev["shade_set"] | 0.0f;
  nex.cmd("pVerdict.pic=" + String(ts_ok && shade_ok ? IC_OK : IC_FAIL));
  nex.cmd("vis pVerdict,1");
  if (!ts_ok) idle_text = "Ne ustreza: t_s > " + String(ts_max) + " µs";
  else if (!shade_ok) idle_text = "Ne ustreza: DIN " + fmt(r["din_d"] | NAN, 1) + " ni " + fmt_shade(set) + " ± 0,5";
  else if (has_ts && has_shade) idle_text = "Ustreza (t_s in stopnja DIN)";
  else if (has_ts) idle_text = "Ustreza: t_s ≤ " + String(ts_max) + " µs";
  else idle_text = "Ustreza: DIN " + fmt_shade(set) + " ± 0,5";
}

// --- live view (mode LIVE) -------------------------------------------------------------------------
// Fixed log scale 1 nA .. 1 mA, one pixel per report (20 per second, ~21 s per screen), then it starts over.
int live_y_of(float na) {
  const float dec = na > 1.0f ? fminf(log10f(na), 6.0f) : 0.0f;
  return GY1 - (int)lroundf(dec / 6.0f * (GY1 - GY0));
}

void live_grid() {
  clear_graph();
  static const char* const LAB[] = {"1n", "10n", "100n", "1µ", "10µ", "100µ", "1m"};
  for (int k = 0; k <= 6; k++) {
    const int y = GY1 - k * (GY1 - GY0) / 6;
    nex.cmd("line " + String(GX0) + "," + String(y) + "," + String(GX1) + "," + String(y) + "," + String(nexcol::DARK));
    xstr(0, y - 8, GX0 - 4, LAB[k], nexcol::GRAY, 2);
  }
  xstr(0, 122, 120, "fototok (A)", nexcol::GRAY, 0);
  xstr(GX1 - 160, 122, 160, "zaslon = 21 s", nexcol::GRAY, 2);
  live_x = GX0;
  live_y = -1;  // no point yet
}

void live_send(bool flash) {
  String s = String("{\"cmd\":\"live\",\"gain\":\"auto\",\"wled\":") + (live_led ? "true" : "false");
  if (flash) s += ",\"flash\":true";
  pico.send((s + "}").c_str());
  live_keep_at = millis() + 20000;  // the Pico stops after 60 s without a live command
}

void live_stop() {
  if (!live_on) return;
  live_on = false;
  pico.send("{\"cmd\":\"live\",\"stop\":true}");
}

void live_enter() {
  nex.cmd("vis pVerdict,0");
  nex.text("tTs", "–");
  nex.text("t3x", "");
  nex.text("tDin", "");
  live_grid();
  status(live_on ? "Meri = IR blisk · dotik grafa = LED" : "Meri = začni · dotik grafa = LED");
}

String fmt_na(float na) {
  const float a = fabsf(na);
  if (a >= 1000.0f) return fmt(na / 1000.0f, a >= 100000.0f ? 1 : 2, " µA");
  return fmt(na, a >= 100.0f ? 0 : a >= 10.0f ? 1 : 2, " nA");
}

void live_show(JsonDocument& ev) {
  const float na = ev["i_na"] | NAN;
  if (!isfinite(na)) return;
  if (live_x < GX0 || live_x >= GX1) live_grid();
  const int x = live_x + 1, y = live_y_of(na);
  if (ev["flash"] | false)
    nex.cmd("line " + String(x) + "," + String(GY0) + "," + String(x) + "," + String(GY1) + "," + String(nexcol::CYAN));
  if (live_y >= 0)
    nex.cmd("line " + String(live_x) + "," + String(live_y) + "," + String(x) + "," + String(y) + "," +
            String(nexcol::YELLOW));
  live_x = x;
  live_y = y;
  if ((int32_t)(millis() - live_text_at) < 250) return;
  live_text_at = millis();
  nex.text("tTs", fmt_na(na));
  nex.text("t3x", "SIG_LO " + fmt(ev["lo"] | NAN, 0) + " · SIG_HI " + fmt(ev["hi"] | NAN, 0) + " · " +
                      (strcmp(ev["range"] | "", "2k7") ? "27k" : "2,7k"));
  String d;
  if (isfinite(iopen_na) && iopen_na > 0 && na > 0) {
    const float t = na / iopen_na;
    d = "prepustnost " + fmt(t * 100.0f, t >= 0.1f ? 1 : 3, " %") + " · DIN " +
        fmt(1.0f + 7.0f / 3.0f * log10f(1.0f / t), 1);
  } else {
    d = (ev["wled"] | false) ? "bela LED vklop" : "bela LED izklop";
  }
  if (ev["sat"] | false) d += " · nasičeno";
  nex.text("tDin", d);
}

void show_result(JsonDocument& r) {
  const char* type = r["type"] | "";
  const bool cycle = !strcmp(type, "cycle");
  if (!strcmp(type, "darken") || cycle) {
    JsonVariantConst st = r["stats"];
    nex.text("tTs", "t_s " + fmt_pm(st["ts"], 1, " µs"));
    if (cycle)  // the combined test: opening instead of 3x dark on the second line
      nex.text("t3x", "odpiranje 90 % po " + fmt((float)(st["t_open90"][0] | NAN) / 1000.0f, 0, " ms") + " · " +
                          String((int)(st["n"] | 0)) + "×");
    else nex.text("t3x", "3× temno " + fmt_pm(st["t3x"], 1, " µs"));
    const float din_l = r["din_l"] | NAN, din_d = r["din_d"] | NAN;
    const float set = r["eval"]["shade_set"] | 0.0f;
    // * = light state entered (mask profile), not measured against a calibration
    if (isfinite(din_l))
      nex.text("tDin", "DIN " + fmt(din_l, 1) + (strcmp(r["din_src"] | "", "known") ? "" : "*") + " → " + fmt(din_d, 1) +
                           (set > 0 ? " (nast. " + fmt_shade(set) + ")" : String()));
    else nex.text("tDin", "ΔDIN " + fmt(7.0f / 3.0f * (float)(st["d_od"][0] | NAN), 1) + " (brez kalibracije)");
  } else if (!strcmp(type, "open")) {
    nex.text("tTs", "50 % po " + fmt((float)(r["t_open50"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("t3x", "90 % po " + fmt((float)(r["t_open90"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("tDin", "začetek " + fmt((float)(r["t_open_start"] | NAN) / 1000.0f, 1, " ms"));
  } else if (!strcmp(type, "threshold")) {
    nex.text("tTs", "Prag " + fmt(r["thr_ma"] | NAN, 1, " mA"));
    nex.text("t3x", String((const char*)(r["note"] | "")));
    nex.text("tDin", "utripanje " + String((int)(r["mod_hz"] | 0)) + " Hz");
  }
  show_verdict(r);
  draw_result_graph(r);
  ntc_c = r["ntc_c"] | ntc_c;
}

// status pictures on the main page; sent only when they change
void update_icons() {
  if (nex.current_page() != P_MAIN) return;
  const int w = net::ap_active() ? IC_AP : net::sta_connected() ? IC_WIFI : IC_WIFIOFF;
  const uint32_t rx = pico.last_rx_ms();
  const int p = (rx && millis() - rx < 25000) ? IC_PICO : IC_PICOOFF;  // the Pico answers "status" every 10 s
  if (w != icon_wifi) nex.cmd("pWifi.pic=" + String(icon_wifi = w));
  if (p != icon_pico) nex.cmd("pPico.pic=" + String(icon_pico = p));
}

// (re)open the main page: the display resets it on every page change
void show_main() {
  nex.page(P_MAIN);
  icon_wifi = icon_pico = -1;
  show_mode();
  if (mode == LIVE) live_enter();
  else if (have_last) show_result(last);
  else nex.cmd("vis pVerdict,0");
  if (mode != LIVE) status(pico.busy() ? String("Merim ...") : idle_text);
  draw_mask_head();
  update_icons();
  next_temp = 0;
}

// one line on the settings page; the details are on the WiFi page
String wifi_line() {
  if (net::is_ap()) return String("Dostopna točka ") + net::AP_SSID + " · " + net::ap_ip();
  String s = net::sta_connected() ? net::home_ssid() + " · " + net::sta_ip() : "Povezujem: " + net::home_ssid();
  if (net::ap_active()) s += " · + dostopna točka";
  return s;
}

void fill_settings() {
  JsonDocument c;
  deserializeJson(c, pico.config_json());
  nex.val("nIr", c["ir_ma"] | 150);
  nex.val("nHz", c["mod_hz"] | 1000);
  nex.val("nDuty", c["mod_duty"] | 50);
  nex.val("nReps", c["reps"] | 1);
  nex.val("cEts", (c["ets"] | true) ? 1 : 0);
  nex.val("nLim", (int32_t)limit_us);
  nex.text("tWifi", wifi_line());
}

// WiFi page (3): sends only when something changed, so the QR codes do not flicker
String wifi_sig;

void fill_wifi() {
  const bool sta = net::sta_connected(), ap = net::ap_active();
  const String home = net::home_ssid();
  const String web_ip = sta ? net::sta_ip() : net::ap_ip();
  const String sig = String(sta ? "s" : "-") + (ap ? "a" : "-") + (net::is_ap() ? "f" : "-") + home + "|" + web_ip;
  if (sig == wifi_sig) return;
  wifi_sig = sig;
  nex.text("wSsid", home.isEmpty() ? String("ni nastavljeno") : home);
  nex.text("wMode", sta ? "povezano" : home.isEmpty() ? "–" : net::is_ap() ? "ni povezave" : "povezujem ...");
  nex.text("wIp", web_ip);
  nex.text("wHost", String(net::HOSTNAME) + ".local");
  nex.text("qWeb", "http://" + web_ip + "/");
  nex.val("cAp", ap ? 1 : 0);
  if (ap) {
    nex.text("qJoin", String("WIFI:T:WPA;S:") + net::AP_SSID + ";P:" + net::AP_PASS + ";;");
    nex.cmd("vis qJoin,1");
    nex.cmd("vis tJoinOff,0");
    nex.text("wHint", String("Telefon poveži z ") + net::AP_SSID + " (geslo " + net::AP_PASS + "), nato odpri " +
                          net::ap_ip() + ".");
  } else {
    nex.cmd("vis qJoin,0");
    nex.cmd("vis tJoinOff,1");
    nex.text("wHint", "Novo domače omrežje nastaviš v spletnem vmesniku; do njega prideš tudi prek dostopne točke.");
  }
}

// --- history page (4): the last measurements from store's index -------------------------------------------
String when(uint32_t t, uint32_t id) {
  if (t < 1700000000u) return "meritev " + String(id);  // clock was not set
  const time_t tt = t;
  struct tm tmv;
  localtime_r(&tt, &tmv);
  char b[24];
  snprintf(b, sizeof b, "%d. %d. %02d:%02d", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_hour, tmv.tm_min);
  return b;
}

const char* mode_name(const char* type) {
  for (int i = 0; i < LIVE; i++)
    if (!strcmp(type, MODE_CMD[i])) return MODE_NAME[i];
  return type;
}

String summary(JsonObjectConst e) {
  const char* type = e["type"] | "";
  if (!strcmp(type, "cycle"))
    return "t_s " + fmt(e["ts"] | NAN, 1, " µs") + " · 90 % po " + fmt((float)(e["t_open90"] | NAN) / 1000.0f, 0, " ms");
  if (!strcmp(type, "darken")) {
    String s = "t_s " + fmt(e["ts"] | NAN, 1, " µs");
    const float din_l = e["din_l"] | NAN;
    if (isfinite(din_l)) s += " · DIN " + fmt(din_l, 1) + " → " + fmt(e["din_d"] | NAN, 1);
    else s += " · ΔDIN " + fmt(7.0f / 3.0f * (float)(e["d_od"] | NAN), 1);
    return s;
  }
  if (!strcmp(type, "open"))
    return "50 % po " + fmt((float)(e["t_open50"] | NAN) / 1000.0f, 1, " ms") + " · 90 % po " +
           fmt((float)(e["t_open90"] | NAN) / 1000.0f, 1, " ms");
  if (!strcmp(type, "threshold")) return "Prag " + fmt(e["thr_ma"] | NAN, 1, " mA");
  return "brez rezultata";
}

void fill_history() {
  JsonDocument idx;
  deserializeJson(idx, store.index_json());
  JsonArrayConst a = idx.as<JsonArrayConst>();
  for (int i = 0; i < HISTORY_ROWS; i++) {
    const int k = (int)a.size() - 1 - i;  // newest first
    const String na = "hA" + String(i), nb = "hB" + String(i);
    if (k < 0) {
      hist_ids[i] = 0;
      nex.text(na.c_str(), "");
      nex.text(nb.c_str(), i == 0 ? "Ni shranjenih meritev" : "");
      continue;
    }
    JsonObjectConst e = a[k];
    hist_ids[i] = e["id"] | 0;
    nex.text(na.c_str(), when(e["time"] | 0, hist_ids[i]) + " · " + mode_name(e["type"] | ""));
    nex.text(nb.c_str(), summary(e));
  }
}

void open_history(int row) {
  if (row < 0 || row >= HISTORY_ROWS || !hist_ids[row]) return;
  JsonDocument r;
  if (!store.load(hist_ids[row], r)) return;
  last.set(r);
  have_last = true;
  full_view = false;
  show_main();
  if (idle_text == "Pripravljen") status("Shranjena meritev " + String(hist_ids[row]));
}

// --- mask page (5): profile, known light state, shade set on the filter --------------------------------
// The same data as the web page's mask box (mask::current); serial number and note are entered on the web page.
constexpr float LIGHT_STEPS[] = {0.0f, 1.5f, 1.7f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f};  // 0 = from calibration

bool same_name(const char* a, const char* b) { return a && b && !strcasecmp(a, b); }

int profile_index(JsonArrayConst profs, JsonVariantConst m) {
  for (size_t i = 0; i < profs.size(); i++)
    if (same_name(profs[i]["maker"], m["maker"] | "") && same_name(profs[i]["model"], m["model"] | "")) return (int)i;
  return -1;
}

String range_text(JsonVariantConst r) {
  return fmt_shade(r[0] | 0.0f) + "–" + fmt_shade(r[1] | 0.0f);
}

uint32_t mask_shown = 0;  // mask::version() the mask page shows

void fill_mask_page() {
  mask_shown = mask::version();
  JsonDocument m, p;
  mask::current(m);
  mask::profiles(p);
  const int i = profile_index(p.as<JsonArrayConst>(), m.as<JsonVariantConst>());
  String name = String((const char*)(m["maker"] | "")) + " " + (const char*)(m["model"] | "");
  name.trim();
  nex.text("tProf", name.length() ? name : String("brez maske"));
  String info;
  if (i >= 0) {
    JsonVariantConst pr = p[i];
    if (!pr["manual"].isNull()) info = "ročno " + range_text(pr["manual"]);
    if (!pr["auto"].isNull()) info += (info.length() ? " · samodejno " : "samodejno ") + range_text(pr["auto"]);
    const uint32_t ts = pr["ts_max_us"] | 0;
    if (ts) info += (info.length() ? " · t_s ≤ " : "t_s ≤ ") + String(ts) + " µs";
    if (!info.length()) info = String((const char*)(pr["note"] | ""));
  } else if (name.length()) {
    info = "ni profila (vpisano v spletnem vmesniku)";
  } else {
    info = "Dotik odpre seznam profilov.";
  }
  nex.text("tInfo", info);
  const float light = m["din_light"] | 0.0f, shade = m["shade_set"] | 0.0f;
  nex.text("tLight", light > 0 ? fmt(light, 1) : String("–"));
  nex.text("tShade", shade > 0 ? fmt_shade(shade) : String("–"));
}

void mask_changed(JsonDocument& m) {
  mask::set_current(m.as<JsonVariantConst>());
  web::broadcast("{\"ev\":\"mask_changed\"}");  // the web page reloads its mask box
  fill_mask_page();
}

// profile i (-1 = none) replaces maker, model, article, light state and t_s limit; serial number, note and the
// shade set on the filter stay
void apply_profile(JsonDocument& m, JsonArrayConst profs, int i) {
  for (const char* k : {"maker", "model", "art", "din_light", "ts_max_us"}) m.remove(k);
  if (i < 0 || i >= (int)profs.size()) return;
  for (const char* k : {"maker", "model", "art", "din_light", "ts_max_us"})
    if (!profs[i][k].isNull()) m[k] = profs[i][k];
}

// --- profile list (page 6): "brez profila" and the stored profiles, PROF_ROWS per screen -----------------------
constexpr int PROF_ROWS = 6;
constexpr uint16_t COL_TEXT = 63423, COL_ACCENT = 64832;  // komponente.md palette
int prof_page = 0;
uint32_t prof_shown = 0;  // mask::version() the list shows

// list entry of the current mask: 0 = none, i + 1 = profile i, -1 = a mask that is not in the profiles
int list_entry(JsonArrayConst profs, JsonVariantConst m) {
  const int i = profile_index(profs, m);
  if (i >= 0) return i + 1;
  return strlen(m["maker"] | "") || strlen(m["model"] | "") ? -1 : 0;
}

void fill_profiles() {
  prof_shown = mask::version();
  JsonDocument m, p;
  mask::current(m);
  mask::profiles(p);
  JsonArrayConst profs = p.as<JsonArrayConst>();
  const int n = (int)profs.size() + 1;
  const int pages = (n + PROF_ROWS - 1) / PROF_ROWS;
  prof_page = constrain(prof_page, 0, pages - 1);
  const int cur = list_entry(profs, m.as<JsonVariantConst>());
  for (int r = 0; r < PROF_ROWS; r++) {
    const int e = prof_page * PROF_ROWS + r;
    String t;
    if (e == 0) t = "brez profila";
    else if (e < n) t = String((const char*)(profs[e - 1]["maker"] | "")) + " " + (const char*)(profs[e - 1]["model"] | "");
    t.trim();
    const String obj = "r" + String(r);
    nex.text(obj.c_str(), t.length() ? "   " + t : String());  // the button has no padding: three spaces
    const uint16_t col = e == cur ? COL_ACCENT : COL_TEXT;
    nex.cmd(obj + ".pco=" + String(col));
    nex.cmd(obj + ".pco2=" + String(col));
  }
  nex.text("tPage", String(prof_page + 1) + " / " + String(pages));
}

void open_profiles() {
  JsonDocument m, p;
  mask::current(m);
  mask::profiles(p);
  const int cur = list_entry(p.as<JsonArrayConst>(), m.as<JsonVariantConst>());
  prof_page = (cur > 0 ? cur : 0) / PROF_ROWS;  // the screen with the current mask
  nex.page(P_PROFILES);
  fill_profiles();
}

void profiles_touch(uint8_t id) {
  if (id == 1) {  // back without a change
    nex.page(P_MASK);
    fill_mask_page();
  } else if (id == 2 || id == 3) {  // previous / next screen
    prof_page += id == 3 ? 1 : -1;
    fill_profiles();
  } else if (id >= 5 && id < 5 + PROF_ROWS) {  // rows r0..r5
    JsonDocument m, p;
    mask::current(m);
    mask::profiles(p);
    JsonArrayConst profs = p.as<JsonArrayConst>();
    const int e = prof_page * PROF_ROWS + (id - 5);
    if (e > (int)profs.size()) return;  // empty row on the last screen
    apply_profile(m, profs, e - 1);
    mask::set_current(m.as<JsonVariantConst>());
    web::broadcast("{\"ev\":\"mask_changed\"}");
    nex.page(P_MASK);
    fill_mask_page();
  }
}

void mask_touch(uint8_t id) {
  JsonDocument m, p;
  mask::current(m);
  mask::profiles(p);
  JsonArrayConst profs = p.as<JsonArrayConst>();
  if (id == 2 || id == 3) {  // previous / next profile; -1 = none
    const int n = (int)profs.size();
    int i = profile_index(profs, m.as<JsonVariantConst>());
    i = id == 3 ? (i + 2) % (n + 1) - 1 : (i + n + 1) % (n + 1) - 1;
    apply_profile(m, profs, i);
  } else if (id == 13) {  // hList over the profile box
    open_profiles();
    return;
  } else if (id == 6 || id == 8) {  // light state down / up through LIGHT_STEPS
    const float v = m["din_light"] | 0.0f;
    const int n = sizeof LIGHT_STEPS / sizeof LIGHT_STEPS[0];
    float nv = v;
    if (id == 8) {
      for (int k = 0; k < n; k++)
        if (LIGHT_STEPS[k] > v + 0.01f) { nv = LIGHT_STEPS[k]; break; }
    } else {
      for (int k = n - 1; k >= 0; k--)
        if (LIGHT_STEPS[k] < v - 0.01f) { nv = LIGHT_STEPS[k]; break; }
    }
    if (nv > 0) m["din_light"] = nv;
    else m.remove("din_light");
  } else if (id == 9 || id == 11) {  // shade set: 0.5 steps 3..14, below 3 = none
    float v = m["shade_set"] | 0.0f;
    if (id == 11) v = v > 0 ? fminf(14.0f, floorf(v * 2.0f + 1.01f) / 2.0f) : 9.0f;
    else v = v > 3.0f ? ceilf(v * 2.0f - 1.01f) / 2.0f : 0.0f;
    if (v > 0) m["shade_set"] = v;
    else m.remove("shade_set");
  } else if (id == 12) {  // no mask
    m.clear();
    m.to<JsonObject>();
  } else {
    return;
  }
  mask_changed(m);
}

// read the numbers one after another, then send them to the Pico; the t_s limit stays here
void save_settings() {
  struct Vals { int32_t ir = 150, hz = 1000, duty = 50, reps = 1, ets = 1, lim = 0; };
  auto v = std::make_shared<Vals>();
  v->lim = limit_us;
  nex.get_val("nIr", [v](bool ok, int32_t x) { if (ok) v->ir = x; });
  nex.get_val("nHz", [v](bool ok, int32_t x) { if (ok) v->hz = x; });
  nex.get_val("nDuty", [v](bool ok, int32_t x) { if (ok) v->duty = x; });
  nex.get_val("nReps", [v](bool ok, int32_t x) { if (ok) v->reps = x; });
  nex.get_val("nLim", [v](bool ok, int32_t x) { if (ok) v->lim = x; });
  nex.get_val("cEts", [v](bool ok, int32_t x) {
    if (ok) v->ets = x;
    JsonDocument d;
    d["cmd"] = "config";
    d["ir_ma"] = constrain(v->ir, 0, 300);
    d["mod_hz"] = constrain(v->hz, 0, 20000);
    d["mod_duty"] = constrain(v->duty, 5, 95);
    d["reps"] = constrain(v->reps, 1, 16);
    d["ets"] = v->ets != 0;
    String s;
    serializeJson(d, s);
    pico.send(s.c_str());
    limit_us = (uint32_t)constrain(v->lim, 0, 99999);
    Preferences p;
    p.begin("ui", false);
    p.putUInt("lim", limit_us);
    p.end();
    show_main();
    status("Nastavitve shranjene");
  });
}

void start_measure() {
  if (pico.busy()) {
    status("Meritev že poteka");
    return;
  }
  had_error = false;
  if (mode == LIVE) {
    if (live_on) {
      live_send(true);  // IR flash
    } else {
      live_on = true;
      live_led = true;
      live_send(false);
      live_grid();
      status("Meri = IR blisk · dotik grafa = LED");
    }
    return;
  }
  send_cmd(MODE_CMD[mode]);
}

void on_touch(uint8_t page, uint8_t id) {
  if (page == P_MAIN) {
    if (id == 6) start_measure();
    else if (id == 7) {
      const bool was_live = mode == LIVE;
      live_stop();
      mode = (Mode)((mode + 1) % N_MODES);
      show_mode();
      if (mode == LIVE) {
        live_enter();
      } else {
        pico.send((String("{\"cmd\":\"config\",\"btn\":\"") + MODE_CMD[mode] + "\"}").c_str());
        if (was_live) show_main();  // the result again instead of the live graph
      }
    } else if (id == 8) {
      live_stop();
      nex.page(P_SETTINGS);
      fill_settings();
    } else if (id == 10) {
      live_stop();
      nex.page(P_HISTORY);
      fill_history();
    } else if (id == 14 && mode == LIVE) {  // touch on the graph: white LED on / off
      if (live_on) {
        live_led = !live_led;
        live_send(false);
      }
    } else if (id == 14 && have_last) {  // touch on the graph
      full_view = !full_view;
      draw_result_graph(last);
    }
  } else if (page == P_SETTINGS) {
    if (id == 6) save_settings();
    else if (id == 7) {
      show_main();
      status("Kalibracija: odstrani masko ...");
      send_cmd("calibrate");
    } else if (id == 8) {  // tWifi row
      nex.page(P_WIFI);
      wifi_sig = "";
      fill_wifi();
    } else if (id == 9) {
      show_main();
    } else if (id == 11) {  // bMask
      nex.page(P_MASK);
      fill_mask_page();
    }
  } else if (page == P_MASK) {
    if (id == 1) {  // back to the settings page (its numbers are global and still filled)
      nex.page(P_SETTINGS);
      fill_settings();
    } else {
      mask_touch(id);
    }
  } else if (page == P_PROFILES) {
    profiles_touch(id);
  } else if (page == P_WIFI) {
    if (id == 1) {  // back: the numbers on settings are global, only the WiFi line changes
      nex.page(P_SETTINGS);
      nex.text("tWifi", wifi_line());
    } else if (id == 2) {  // cAp
      net::set_ap(!net::ap_active());
      wifi_sig = "";
      fill_wifi();
    }
  } else if (page == P_HISTORY) {
    if (id == 1) show_main();
    else if (id >= 2 && id < 2 + 2 * HISTORY_ROWS) open_history((id - 2) / 2);  // hA_i = 2 + 2i, hB_i = 3 + 2i
  }
}
}  // namespace

void begin() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // history times; NTP sets the same zone
  tzset();
  Preferences p;
  p.begin("ui", true);
  limit_us = p.getUInt("lim", 0);
  p.end();
  nex.begin(on_touch);
  show_mode();
  status("Zagon ...");
}

void loop() {
  nex.loop();
  static uint32_t next_second = 0;
  if ((int32_t)(millis() - next_second) >= 0) {
    next_second = millis() + 1000;
    if (nex.current_page() == P_WIFI) fill_wifi();
    if (nex.current_page() == P_MASK && mask::version() != mask_shown) fill_mask_page();  // changed on the web page
    if (nex.current_page() == P_MAIN && mask::version() != mask_head_shown) draw_mask_head();
    if (nex.current_page() == P_PROFILES && mask::version() != prof_shown) fill_profiles();
    update_icons();
  }
  if (live_on && (int32_t)(millis() - live_keep_at) >= 0) live_send(false);
  if ((int32_t)(millis() - next_temp) >= 0 && nex.current_page() == P_MAIN) {
    next_temp = millis() + 3000;
    String s = "Kaseta " + fmt(ntc_c, 1, " °C");
    if (isfinite(ambient.celsius())) s += "  okolica " + fmt(ambient.celsius(), 1, " °C");
    if (isfinite(ambient.humidity())) s += " " + fmt(ambient.humidity(), 0, " %");
    nex.text("tTemp", s);
  }
}

void on_pico_event(JsonDocument& ev) {
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "hello") || !strcmp(e, "pong")) {
    if (!had_error) status(idle_text);
  } else if (!strcmp(e, "busy")) {
    status("Merim ...");
  } else if (!strcmp(e, "progress")) {
    status("Merim " + String((int)(ev["run"] | 0)) + "/" + String((int)(ev["of"] | 0)));
  } else if (!strcmp(e, "step")) {
    status("Prag: " + fmt(ev["ma"] | NAN, 1, " mA") + ((ev["dark"] | false) ? " zatemni" : " ne zatemni"));
  } else if (!strcmp(e, "result")) {
    last.set(ev);
    have_last = true;
    full_view = false;
    if (nex.current_page() == P_MAIN) show_result(last);
  } else if (!strcmp(e, "error")) {
    had_error = true;
    const char* s = short_error(ev["code"] | "");
    status(String(s ? s : (const char*)(ev["msg"] | "Napaka")));
  } else if (!strcmp(e, "calibrated")) {
    iopen_na = ev["iopen_na"] | NAN;
    status("Kalibrirano: brez maske " + fmt((float)(ev["iopen_na"] | NAN) / 1000.0f, 1, " µA"));
  } else if (!strcmp(e, "light")) {
    status("Svetloba " + fmt((float)(ev["i_l_na"] | NAN) / 1000.0f, 1, " µA") + ", obseg " +
           String((const char*)(ev["range"] | "")));
  } else if (!strcmp(e, "status")) {
    ntc_c = ev["ntc_c"] | NAN;
    iopen_na = (ev["cal"] | false) ? (float)(ev["iopen_na"] | NAN) : NAN;
  } else if (!strcmp(e, "done")) {
    if (!had_error) status(idle_text);
  } else if (!strcmp(e, "live")) {  // also when the web page started it
    if (mode == LIVE && nex.current_page() == P_MAIN) live_show(ev);
  } else if (!strcmp(e, "live_end")) {
    live_on = false;
    if (mode == LIVE && nex.current_page() == P_MAIN) status("Ustavljeno · Meri = začni");
  }
}

void on_saved(uint32_t id) { (void)id; }

uint32_t ts_limit() { return limit_us; }

void refresh() {
  nex.reinit();
  show_main();
}
}  // namespace ui
