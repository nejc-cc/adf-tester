#include "ui.h"
#include <Preferences.h>
#include <memory>
#include <time.h>
#include "ambient.h"
#include "net.h"
#include "nextion.h"
#include "pico_link.h"
#include "store.h"

namespace ui {
namespace {
enum Mode : uint8_t { DARKEN, OPEN, THRESH };
const char* const MODE_NAME[] = {"Zatemnitev", "Odpiranje", "Prag občutljivosti"};
const char* const MODE_CMD[] = {"darken", "open", "threshold"};

// pages and pictures as in firmware/nextion/komponente.md
enum Page : uint8_t { P_MAIN = 0, P_SETTINGS = 1, P_NUMPAD = 2, P_WIFI = 3, P_HISTORY = 4 };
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

void send_cmd(const char* c) { pico.send((String("{\"cmd\":\"") + c + "\"}").c_str()); }

void xstr(int x, int y, int w, const String& s, uint16_t col, int align = 1) {
  nex.cmd("xstr " + String(x) + "," + String(y) + "," + String(w) + ",16,1," + String(col) + ",0," + String(align) +
          ",1,3,\"" + s + "\"");
}

void clear_graph() { nex.cmd("fill 0,120,480,200,0"); }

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
  if (!strcmp(type, "darken")) {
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

// green / red mark next to t_s when a limit is set; the explanation goes to tStat
void show_verdict(JsonDocument& r) {
  const float ts = r["stats"]["ts"][0] | NAN;
  if (strcmp(r["type"] | "", "darken") || !limit_us || !isfinite(ts)) {
    nex.cmd("vis pVerdict,0");
    idle_text = "Pripravljen";
    return;
  }
  const bool ok = ts <= (float)limit_us;
  nex.cmd("pVerdict.pic=" + String(ok ? IC_OK : IC_FAIL));
  nex.cmd("vis pVerdict,1");
  idle_text = String(ok ? "Ustreza: t_s ≤ " : "Ne ustreza: t_s > ") + String(limit_us) + " µs";
}

void show_result(JsonDocument& r) {
  const char* type = r["type"] | "";
  if (!strcmp(type, "darken")) {
    JsonVariantConst st = r["stats"];
    nex.text("tTs", "t_s " + fmt_pm(st["ts"], 1, " µs"));
    nex.text("t3x", "3× temno " + fmt_pm(st["t3x"], 1, " µs"));
    const float din_l = r["din_l"] | NAN, din_d = r["din_d"] | NAN;
    if (isfinite(din_l)) nex.text("tDin", "DIN " + fmt(din_l, 1) + " → " + fmt(din_d, 1));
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
  if (have_last) show_result(last);
  else nex.cmd("vis pVerdict,0");
  status(pico.busy() ? String("Merim ...") : idle_text);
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
  for (int i = 0; i < 3; i++)
    if (!strcmp(type, MODE_CMD[i])) return MODE_NAME[i];
  return type;
}

String summary(JsonObjectConst e) {
  const char* type = e["type"] | "";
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
  send_cmd(MODE_CMD[mode]);
}

void on_touch(uint8_t page, uint8_t id) {
  if (page == P_MAIN) {
    if (id == 6) start_measure();
    else if (id == 7) {
      mode = (Mode)((mode + 1) % 3);
      show_mode();
      pico.send((String("{\"cmd\":\"config\",\"btn\":\"") + MODE_CMD[mode] + "\"}").c_str());
    } else if (id == 8) {
      nex.page(P_SETTINGS);
      fill_settings();
    } else if (id == 10) {
      nex.page(P_HISTORY);
      fill_history();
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
    }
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
    update_icons();
  }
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
    status(String((const char*)(ev["msg"] | "Napaka")));
  } else if (!strcmp(e, "calibrated")) {
    status("Kalibrirano: brez maske " + fmt((float)(ev["iopen_na"] | NAN) / 1000.0f, 1, " µA"));
  } else if (!strcmp(e, "light")) {
    status("Svetloba " + fmt((float)(ev["i_l_na"] | NAN) / 1000.0f, 1, " µA") + ", obseg " +
           String((const char*)(ev["range"] | "")));
  } else if (!strcmp(e, "status")) {
    ntc_c = ev["ntc_c"] | NAN;
  } else if (!strcmp(e, "done")) {
    if (!had_error) status(idle_text);
  }
}

void on_saved(uint32_t id) { (void)id; }

void refresh() {
  nex.reinit();
  show_main();
}
}  // namespace ui
