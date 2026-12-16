#include "ui.h"
#include <Preferences.h>
#include <algorithm>
#include <atomic>
#include <vector>
#include <memory>
#include <time.h>
#include "ambient.h"
#include "mask.h"
#include "net.h"
#include "nextion.h"
#include "pico_link.h"
#include "roomlight.h"
#include "store.h"
#include "web.h"

namespace ui {
namespace {
// Display language: 1 = English, 0 = Slovenian. The display keeps it in main.vLang; every page's preinit picks its
// background pictures by it, so a page must be entered again after vLang changes. Texts sent from here go through L().
uint8_t disp_lang = 1;
const char* L(const char* sl, const char* en) { return disp_lang ? en : sl; }

// LIVE is not a measurement: Meri starts the live sensor view (and then fires an IR flash), touching the graph
// switches the white LED, changing the mode stops it.
enum Mode : uint8_t { DARKEN, OPEN, CYCLE, THRESH, LIVE, N_MODES };
const char* const MODE_NAME[] = {"Zatemnitev", "Odpiranje", "Zatemnitev + odpiranje", "Prag občutljivosti",
                                 "Senzor v živo"};
const char* const MODE_NAME_EN[] = {"Darkening", "Opening", "Darkening + opening", "Sensitivity threshold",
                                    "Live sensor"};
const char* const MODE_CMD[] = {"darken", "open", "cycle", "threshold", "live"};
const char* mode_text(int m) { return L(MODE_NAME[m], MODE_NAME_EN[m]); }

// pages and pictures as in firmware/nextion/komponente.md
enum Page : uint8_t { P_MAIN = 0, P_SETTINGS = 1, P_NUMPAD = 2, P_WIFI = 3, P_HISTORY = 4, P_MASK = 5, P_PROFILES = 6,
                      P_KBD = 7 };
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
// display: brightness % and sleep after so many seconds without a touch (Nextion thsp; 0 = never), and the
// language (disp_lang). The web task sets disp_new_* (-1 = no change); the main loop saves them to NVS and sends
// them (Serial2 belongs to the main loop).
int disp_dim = 100, disp_sleep = 0;
std::atomic<int> disp_new_dim{-1}, disp_new_sleep{-1}, disp_new_lang{-1};
uint32_t disp_save_at = 0;  // NVS write a little after the last change (a slider sends many), never while measuring
bool lang_redraw = false;   // the language changed while the display slept: redraw the page when it wakes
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
void show_mode() { nex.text("tMode", mode_text(mode)); }

// Pico errors whose message is wider than tStat (292 px, font 1); the web page shows the full message.
// sl = nullptr: the Pico's own (Slovenian) message is short enough, the entry is there for English.
const char* short_error(const char* code) {
  static const struct { const char* code; const char* sl; const char* en; } T[] = {
      {"ambient", "Svetloba okolice: pokrij s krpo.", "Ambient light: cover with a cloth."},
      {"too_bright", "Preveč svetlobe: zmanjšaj tok (RV1).", "Too much light: lower the LED (RV1)."},
      {"too_dark", "Premalo svetlobe: maska temna ali LED?", "Too little light: helmet dark or LED?"},
      {"no_dark", "Maska ni zatemnila: preveri IR.", "Helmet did not darken: check the IR."},
      {"no_dark_some", "Maska ni zatemnila v vseh ponovitvah.", "Helmet did not darken in every run."},
      {"no_reopen", "Maska se ni odprla v 5 s: zakasnitev?", "Helmet did not open in 5 s: delay?"},
      {"hold_open", "Maska se je med držanjem odprla.", "Helmet opened while held dark."},
      {"no_open_some", "Maska se ni odprla v času zajema.", "Helmet did not open within the capture."},
      {"save", "Meritev ni shranjena.", "Measurement not saved."},
      {"capture", nullptr, "Capture failed."},
      {"busy", nullptr, "A test is running."},
      {"cmd", nullptr, "Unknown command."},
      {"json", nullptr, "Invalid command (JSON)."},
  };
  for (const auto& t : T)
    if (!strcmp(code, t.code)) return L(t.sl, t.en);
  return nullptr;
}

// display text of a Pico error: the short one, else the Pico's own message, else `none`
String err_text(const char* code, const char* msg, const char* none) {
  const char* s = short_error(code);
  return String(s ? s : *msg ? msg : none);
}

void send_cmd(const char* c) { pico.send((String("{\"cmd\":\"") + c + "\"}").c_str()); }
// a command that uses the sensor: first the room light (roomlight.h), then the Pico
bool measure_cmd(const char* c) { return roomlight::start(String("{\"cmd\":\"") + c + "\"}"); }
bool sensor_taken() { return pico.busy() || roomlight::waiting(); }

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
  xstr(64, 122, 286, name.length() ? name : String(L("brez maske", "no helmet")), name.length() ? 63423 : nexcol::GRAY, 1);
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
  xstr(GX1 - 120, 122, 120, full_view ? L("cel zajem", "full capture") : L("prehod", "transition"), nexcol::GRAY, 2);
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

// dark state of a result or history entry; beyond the measuring range only its lower bound ("> 11,5")
String dark_text(JsonVariantConst x) {
  if ((x["dark_over"] | false) && !x["din_d_min"].isNull()) return "> " + fmt(x["din_d_min"] | NAN, 1);
  return fmt(x["din_d"] | NAN, 1);
}

// the evaluation the ESP32 added (t_s limit, set shade ± 0.5): only for a darkening with a limit or a shade
bool rated(JsonDocument& r) {
  JsonVariantConst ev = r["eval"];
  const char* type = r["type"] | "";
  return (!strcmp(type, "darken") || !strcmp(type, "cycle")) && (!ev["ts_ok"].isNull() || !ev["shade_ok"].isNull());
}

// its explanation for tStat, "" when the result is not rated
String verdict_text(JsonDocument& r) {
  if (!rated(r)) return String();
  JsonVariantConst ev = r["eval"];
  const bool has_ts = !ev["ts_ok"].isNull(), has_shade = !ev["shade_ok"].isNull();
  const bool ts_ok = ev["ts_ok"] | true, shade_ok = ev["shade_ok"] | true;
  const uint32_t ts_max = ev["ts_max"] | 0;
  const float set = ev["shade_set"] | 0.0f;
  if (!ts_ok) return L("Ne ustreza: t_s > ", "Fail: t_s > ") + String(ts_max) + " µs";
  if (!shade_ok)
    return L("Ne ustreza: DIN ", "Fail: DIN ") + fmt(r["din_d"] | NAN, 1) + L(" ni ", " is not ") + fmt_shade(set) +
           " ± 0,5";
  if (has_ts && has_shade) return L("Ustreza (t_s in stopnja DIN)", "Pass (t_s and DIN shade)");
  if (has_ts) return L("Ustreza: t_s ≤ ", "Pass: t_s ≤ ") + String(ts_max) + " µs";
  return L("Ustreza: DIN ", "Pass: DIN ") + fmt_shade(set) + " ± 0,5";
}

// tStat while nothing runs: the verdict of the shown result, else "ready"
String idle_text() {
  const String v = have_last ? verdict_text(last) : String();
  return v.length() ? v : String(L("Pripravljen", "Ready"));
}

// green / red mark next to t_s; the explanation goes to tStat (idle_text)
void show_verdict(JsonDocument& r) {
  if (!rated(r)) {
    nex.cmd("vis pVerdict,0");
    return;
  }
  JsonVariantConst ev = r["eval"];
  nex.cmd("pVerdict.pic=" + String((ev["ts_ok"] | true) && (ev["shade_ok"] | true) ? IC_OK : IC_FAIL));
  nex.cmd("vis pVerdict,1");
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
  xstr(0, 122, 120, L("fototok (A)", "photocurrent (A)"), nexcol::GRAY, 0);
  xstr(GX1 - 160, 122, 160, L("zaslon = 21 s", "screen = 21 s"), nexcol::GRAY, 2);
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
  status(live_on ? L("Meri = IR blisk · dotik grafa = LED", "Start = IR flash · touch graph = LED")
                 : L("Meri = začni · dotik grafa = LED", "Start = measure · touch graph = LED"));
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
    d = L("prepustnost ", "transm. ") + fmt(t * 100.0f, t >= 0.1f ? 1 : 3, " %") + " · DIN " +
        fmt(1.0f + 7.0f / 3.0f * log10f(1.0f / t), 1);
  } else {
    d = (ev["wled"] | false) ? L("bela LED vklop", "white LED on") : L("bela LED izklop", "white LED off");
  }
  if (ev["sat"] | false) d += L(" · nasičeno", " · saturated");
  nex.text("tDin", d);
}

// threshold notes come from the Pico in Slovenian
String note_text(const char* note) {
  static const char* const N[][2] = {
      {"Maska ne zatemni niti pri največjem toku.", "No darkening even at the highest current."},
      {"Meritev prekinjena.", "Test aborted."},
      {"Maska se ni odprla.", "The helmet did not open."},
      {"Maska zatemni že pri najmanjšem toku.", "Darkens already at the lowest current."},
  };
  if (disp_lang)
    for (const auto& n : N)
      if (!strcmp(note, n[0])) return n[1];
  return note;
}

void show_result(JsonDocument& r) {
  const char* type = r["type"] | "";
  const bool cycle = !strcmp(type, "cycle");
  if (!strcmp(type, "darken") || cycle) {
    JsonVariantConst st = r["stats"];
    nex.text("tTs", "t_s " + fmt_pm(st["ts"], 1, " µs"));
    if (cycle)  // the combined test: opening instead of 3x dark on the second line
      nex.text("t3x", L("odpiranje 90 % po ", "opening 90 % after ") +
                          fmt((float)(st["t_open90"][0] | NAN) / 1000.0f, 0, " ms") + " · " +
                          String((int)(st["n"] | 0)) + "×");
    else nex.text("t3x", L("3× temno ", "3× dark ") + fmt_pm(st["t3x"], 1, " µs"));
    const float din_l = r["din_l"] | NAN, din_d = r["din_d"] | NAN;
    const float set = r["eval"]["shade_set"] | 0.0f;
    // * = light state entered (mask profile), not measured against a calibration
    if (isfinite(din_l))
      nex.text("tDin", "DIN " + fmt(din_l, 1) + (strcmp(r["din_src"] | "", "known") ? "" : "*") + " → " + dark_text(r) +
                           (set > 0 ? L(" (nast. ", " (set ") + fmt_shade(set) + ")" : String()));
    else if (r["dark_over"] | false)
      nex.text("tDin", "ΔDIN > " + fmt(7.0f / 3.0f * (float)(r["d_od_max"] | NAN), 1) +
                           L(" (brez kalibracije)", " (not calibrated)"));
    else nex.text("tDin", "ΔDIN " + fmt(7.0f / 3.0f * (float)(st["d_od"][0] | NAN), 1) +
                              L(" (brez kalibracije)", " (not calibrated)"));
  } else if (!strcmp(type, "open")) {
    nex.text("tTs", L("50 % po ", "50 % after ") + fmt((float)(r["t_open50"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("t3x", L("90 % po ", "90 % after ") + fmt((float)(r["t_open90"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("tDin", L("začetek ", "start ") + fmt((float)(r["t_open_start"] | NAN) / 1000.0f, 1, " ms"));
  } else if (!strcmp(type, "threshold")) {
    nex.text("tTs", L("Prag ", "Threshold ") + fmt(r["thr_ma"] | NAN, 1, " mA"));
    nex.text("t3x", note_text(r["note"] | ""));
    nex.text("tDin", L("utripanje ", "modulation ") + String((int)(r["mod_hz"] | 0)) + " Hz");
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
  if (mode != LIVE) status(pico.busy() ? String(L("Merim ...", "Measuring ...")) : idle_text());
  draw_mask_head();
  update_icons();
  next_temp = 0;
}

// one line on the settings page; the details are on the WiFi page
String wifi_line() {
  if (net::is_ap()) return String(L("Dostopna točka ", "Access point ")) + net::AP_SSID + " · " + net::ap_ip();
  String s = net::sta_connected() ? net::home_ssid() + " · " + net::sta_ip()
                                  : L("Povezujem: ", "Connecting: ") + net::home_ssid();
  if (net::ap_active()) s += L(" · + dostopna točka", " · + access point");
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
  nex.text("wSsid", home.isEmpty() ? String(L("ni nastavljeno", "not set")) : home);
  nex.text("wMode", sta              ? L("povezano", "connected")
                    : home.isEmpty() ? "–"
                    : net::is_ap()   ? L("ni povezave", "no connection")
                                     : L("povezujem ...", "connecting ..."));
  nex.text("wIp", web_ip);
  nex.text("wHost", String(net::HOSTNAME) + ".local");
  nex.text("qWeb", "http://" + web_ip + "/");
  nex.val("cAp", ap ? 1 : 0);
  if (ap) {
    nex.text("qJoin", String("WIFI:T:WPA;S:") + net::AP_SSID + ";P:" + net::AP_PASS + ";;");
    nex.cmd("vis qJoin,1");
    nex.cmd("vis tJoinOff,0");
    nex.text("wHint", String(L("Telefon poveži z ", "Connect the phone to ")) + net::AP_SSID + L(" (geslo ", " (password ") +
                          net::AP_PASS + L("), nato odpri ", "), then open ") + net::ap_ip() + ".");
  } else {
    nex.cmd("vis qJoin,0");
    nex.text("tJoinOff", L("Dostopna točka je izklopljena", "Access point is off"));
    nex.cmd("vis tJoinOff,1");
    nex.text("wHint", L("Novo domače omrežje nastaviš v spletnem vmesniku; do njega prideš tudi prek dostopne točke.",
                        "Set a new home network in the web interface; it is also reachable through the access point."));
  }
}

// --- history page (4): the last measurements from store's index -------------------------------------------
String when(uint32_t t, uint32_t id) {
  if (t < 1700000000u) return L("meritev ", "test ") + String(id);  // clock was not set
  const time_t tt = t;
  struct tm tmv;
  localtime_r(&tt, &tmv);
  char b[24];
  snprintf(b, sizeof b, "%d. %d. %02d:%02d", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_hour, tmv.tm_min);
  return b;
}

const char* mode_name(const char* type) {
  for (int i = 0; i < LIVE; i++)
    if (!strcmp(type, MODE_CMD[i])) return mode_text(i);
  return type;
}

String summary(JsonObjectConst e) {
  const char* type = e["type"] | "";
  if (!strcmp(type, "cycle"))
    return "t_s " + fmt(e["ts"] | NAN, 1, " µs") + L(" · 90 % po ", " · 90 % after ") +
           fmt((float)(e["t_open90"] | NAN) / 1000.0f, 0, " ms");
  if (!strcmp(type, "darken")) {
    String s = "t_s " + fmt(e["ts"] | NAN, 1, " µs");
    const float din_l = e["din_l"] | NAN;
    if (isfinite(din_l)) s += " · DIN " + fmt(din_l, 1) + " → " + dark_text(e);
    else if (e["dark_over"] | false) s += " · ΔDIN > " + fmt(7.0f / 3.0f * (float)(e["d_od_max"] | NAN), 1);
    else s += " · ΔDIN " + fmt(7.0f / 3.0f * (float)(e["d_od"] | NAN), 1);
    return s;
  }
  if (!strcmp(type, "open"))
    return L("50 % po ", "50 % after ") + fmt((float)(e["t_open50"] | NAN) / 1000.0f, 1, " ms") +
           L(" · 90 % po ", " · 90 % after ") + fmt((float)(e["t_open90"] | NAN) / 1000.0f, 1, " ms");
  if (!strcmp(type, "threshold")) return L("Prag ", "Threshold ") + fmt(e["thr_ma"] | NAN, 1, " mA");
  return L("brez rezultata", "no result");
}

void fill_history() {
  JsonDocument idx;
  store.recent(HISTORY_ROWS, idx);  // not the whole index: on the card it holds up to 1000 entries
  JsonArrayConst a = idx.as<JsonArrayConst>();
  for (int i = 0; i < HISTORY_ROWS; i++) {
    const int k = (int)a.size() - 1 - i;  // newest first
    const String na = "hA" + String(i), nb = "hB" + String(i);
    if (k < 0) {
      hist_ids[i] = 0;
      nex.text(na.c_str(), "");
      nex.text(nb.c_str(), i == 0 ? L("Ni shranjenih meritev", "No stored measurements") : "");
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
  if (!rated(last)) status(L("Shranjena meritev ", "Stored measurement ") + String(hist_ids[row]));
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
  nex.text("tProf", name.length() ? name : String(L("brez maske", "no helmet")));
  String info;
  if (i >= 0) {
    JsonVariantConst pr = p[i];
    if (!pr["manual"].isNull()) info = L("ročno ", "manual ") + range_text(pr["manual"]);
    if (!pr["auto"].isNull())
      info += (info.length() ? L(" · samodejno ", " · auto ") : L("samodejno ", "auto ")) + range_text(pr["auto"]);
    const uint32_t ts = pr["ts_max_us"] | 0;
    if (ts) info += (info.length() ? " · t_s ≤ " : "t_s ≤ ") + String(ts) + " µs";
    if (!info.length()) info = String((const char*)(pr["note"] | ""));
  } else if (name.length()) {
    info = L("ni profila (vpisano v spletnem vmesniku)", "no profile (entered on the web page)");
  } else {
    info = L("Dotik odpre seznam profilov.", "Touch to open the profile list.");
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
constexpr uint16_t COL_TEXT = 63423, COL_TEXT2 = 42326, COL_ACCENT = 64832;  // komponente.md palette
int prof_page = 0;
uint32_t prof_shown = 0;  // mask::version() the list shows
bool list_wiz = false;    // the page shows a wizard step instead of the profile picker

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
    if (e == 0) t = L("brez profila", "no profile");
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
  list_wiz = false;
  nex.page(P_PROFILES);
  nex.text("tTitle", L("Profil maske", "Helmet profile"));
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
    status(L("Nastavitve shranjene", "Settings saved"));
  });
}

const char* busy_text() { return L("Meritev že poteka", "A test is already running"); }

void start_measure() {
  if (sensor_taken()) {
    status(busy_text());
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
      status(L("Meri = IR blisk · dotik grafa = LED", "Start = IR flash · touch graph = LED"));
    }
    return;
  }
  if (!measure_cmd(MODE_CMD[mode])) status(busy_text());
}

// --- wizard: one mask from the maker to the result (firmware/README.md, "Čarovnik") -----------------------------
// Lists use the profiles page (tTitle, rows r0..r5), text entry the keyboard page (kbd). Before the test the data
// become the current mask, so the measurement carries them, as on the web page.
enum WizStep : uint8_t { W_OFF, W_MAKER, W_MAKER_KB, W_MODEL, W_MODEL_KB, W_SN, W_OWNER, W_SHADE, W_PREP, W_RUN, W_RESULT };
WizStep wiz = W_OFF;
struct WizData {
  String maker, model, sn, owner;
  int prof = -1;      // index in mask::profiles, -1 = typed in
  float shade = 0;    // 0 = none
  bool custom_maker = false, custom_model = false;
};
WizData wd;
std::vector<String> wiz_items;    // rows of the list step, all screens
std::vector<uint16_t> wiz_cols;   // their colours
std::vector<int> wiz_ref;         // what a row stands for (profile index, shade x 2 ...), -1 = an action
int wiz_page = 0;
bool wiz_err = false;             // the last wizard test reported an error: its code and the Pico's message
String wiz_err_code, wiz_err_msg;
constexpr uint16_t COL_OK = 20047, COL_FAIL = 62090;

void wiz_fill() {
  const int n = wiz_items.size();
  const int pages = max(1, (n + PROF_ROWS - 1) / PROF_ROWS);
  wiz_page = constrain(wiz_page, 0, pages - 1);
  for (int r = 0; r < PROF_ROWS; r++) {
    const int e = wiz_page * PROF_ROWS + r;
    const String obj = "r" + String(r);
    nex.text(obj.c_str(), e < n && wiz_items[e].length() ? "   " + wiz_items[e] : String());
    const uint16_t col = e < n ? wiz_cols[e] : COL_TEXT;
    nex.cmd(obj + ".pco=" + String(col));
    nex.cmd(obj + ".pco2=" + String(col));
  }
  nex.text("tPage", pages > 1 ? String(wiz_page + 1) + " / " + String(pages) : String());
}

void wiz_row(const String& s, int ref, uint16_t col = COL_TEXT) {
  wiz_items.push_back(s);
  wiz_ref.push_back(ref);
  wiz_cols.push_back(col);
}

void wiz_list(const char* title) {
  list_wiz = true;
  if (nex.current_page() != P_PROFILES) nex.page(P_PROFILES);
  nex.text("tTitle", title);
  wiz_fill();
}

void wiz_kb(const char* title, const String& value) {
  nex.page(P_KBD);
  nex.text("kTitle", title);
  nex.text("kIn", value);
}

void wiz_end() {
  wiz = W_OFF;
  list_wiz = false;
  show_main();
}

void wiz_go(WizStep s);

// the data as the current mask (as the web page's Helmet box); profile values from the profile
void wiz_apply() {
  JsonDocument m, p;
  mask::profiles(p);
  JsonArrayConst profs = p.as<JsonArrayConst>();
  m["maker"] = wd.maker;
  m["model"] = wd.model;
  if (wd.prof >= 0 && wd.prof < (int)profs.size()) {
    for (const char* k : {"art", "din_light", "ts_max_us"})
      if (!profs[wd.prof][k].isNull()) m[k] = profs[wd.prof][k];
  }
  if (wd.sn.length()) m["sn"] = wd.sn;
  if (wd.owner.length()) m["owner"] = wd.owner;
  if (wd.shade > 0) m["shade_set"] = wd.shade;
  mask::set_current(m.as<JsonVariantConst>());
  web::broadcast("{\"ev\":\"mask_changed\"}");
}

void wiz_run() {
  if (sensor_taken()) {
    status(busy_text());
    return;
  }
  wiz_apply();
  wiz = W_RUN;
  wiz_err = false;
  list_wiz = false;
  live_stop();
  show_main();
  had_error = false;
  status(L("Merim ...", "Measuring ..."));
  measure_cmd("cycle");  // darkening + opening: the best check of a mask (after the room light, if that is on)
}

void wiz_result() {
  wiz_items.clear();
  wiz_cols.clear();
  wiz_ref.clear();
  const char* type = last["type"] | "";
  if (had_error || !have_last || strcmp(type, "cycle")) {
    wiz_row(L("Test ni uspel", "Test failed") +
                (wiz_err ? ": " + err_text(wiz_err_code.c_str(), wiz_err_msg.c_str(), L("napaka", "error")) : String()),
            -1, COL_FAIL);
    wiz_row("", -1);
    wiz_row(L("Ponovi test", "Repeat the test"), 1, COL_ACCENT);
    wiz_row(L("Nazaj na pripravo", "Back to the preparation"), 2);
    wiz_row("", -1);
    wiz_row(L("Konec", "Finish"), 3);
  } else {
    JsonVariantConst ev = last["eval"];
    const bool has_ts = !ev["ts_ok"].isNull(), has_shade = !ev["shade_ok"].isNull();
    const bool ok = (ev["ts_ok"] | true) && (ev["shade_ok"] | true);
    if (!has_ts && !has_shade) wiz_row(L("Brez ocene (ni meje t_s ne stopnje)", "Not rated (no t_s limit, no shade set)"), -1);
    else wiz_row(ok ? L("USTREZA", "PASS") : L("NE USTREZA", "FAIL"), -1, ok ? COL_OK : COL_FAIL);
    const uint32_t ts_max = ev["ts_max"] | 0;
    wiz_row("t_s " + fmt(last["stats"]["ts"][0] | NAN, 1, " µs") +
                (ts_max ? L(" (meja ", " (limit ") + String(ts_max) + " µs)" : String()), -1,
            has_ts ? ((ev["ts_ok"] | true) ? COL_TEXT : COL_FAIL) : COL_TEXT);
    const float set = ev["shade_set"] | 0.0f;
    wiz_row(L("Temno stanje DIN ", "Dark state DIN ") + dark_text(last) +
                (set > 0 ? L(" (nastavljeno ", " (set ") + fmt_shade(set) + ")" : String()), -1,
            has_shade ? ((ev["shade_ok"] | true) ? COL_TEXT : COL_FAIL) : COL_TEXT);
    if (last["dark_over"] | false) wiz_row(L("Zunaj merilnega območja: ni ocenjeno", "Beyond the measuring range: not rated"), -1);
    wiz_row(L("Graf in podrobnosti", "Graph and details"), 4);
    wiz_row(L("Naslednja maska istega modela", "Next helmet of the same model"), 5, COL_ACCENT);
    wiz_row(L("Nova maska", "New helmet"), 6);
  }
  wiz_page = 0;
  wiz_list(L("7/7 Rezultat", "7/7 Result"));
}

void wiz_go(WizStep s) {
  wiz = s;
  wiz_items.clear();
  wiz_cols.clear();
  wiz_ref.clear();
  wiz_page = 0;
  JsonDocument p;
  mask::profiles(p);
  JsonArrayConst profs = p.as<JsonArrayConst>();
  switch (s) {
    case W_MAKER: {
      std::vector<String> makers;
      for (JsonVariantConst q : profs) {
        const String mk = q["maker"] | "";
        bool seen = !mk.length();
        for (const String& x : makers) seen = seen || x.equalsIgnoreCase(mk);
        if (!seen) makers.push_back(mk);
      }
      std::sort(makers.begin(), makers.end(), [](const String& a, const String& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
      for (const String& mk : makers) wiz_row(mk, 0, mk.equalsIgnoreCase(wd.maker) ? COL_ACCENT : COL_TEXT);
      wiz_row(L("Drug proizvajalec ...", "Other manufacturer ..."), -1, COL_TEXT2);
      wiz_list(L("1/7 Proizvajalec", "1/7 Manufacturer"));
      break;
    }
    case W_MAKER_KB: wiz_kb(L("Proizvajalec", "Manufacturer"), wd.maker); break;
    case W_MODEL: {
      std::vector<int> idx;
      for (size_t i = 0; i < profs.size(); i++)
        if (wd.maker.equalsIgnoreCase(profs[i]["maker"] | "")) idx.push_back(i);
      std::sort(idx.begin(), idx.end(), [&](int a, int b) { return strcasecmp(profs[a]["model"] | "", profs[b]["model"] | "") < 0; });
      for (int i : idx) {
        const char* art = profs[i]["art"] | "";
        wiz_row(String((const char*)(profs[i]["model"] | "")) + (*art ? String(" · ") + art : String()), i,
                i == wd.prof ? COL_ACCENT : COL_TEXT);
      }
      wiz_row(L("Drug model ...", "Other model ..."), -1, COL_TEXT2);
      wiz_list("2/7 Model");
      break;
    }
    case W_MODEL_KB: wiz_kb("Model", wd.model); break;
    case W_SN: wiz_kb(L("3/7 Serijska številka", "3/7 Serial number"), wd.sn); break;
    case W_OWNER:
      if (!wd.owner.length()) wd.owner = store.owner_of(wd.sn);  // a known mask: its customer
      wiz_kb(L("4/7 Stranka (lastnik)", "4/7 Customer (owner)"), wd.owner);
      break;
    case W_SHADE: {
      float lo = 5, hi = 14;
      if (wd.prof >= 0 && wd.prof < (int)profs.size() && profs[wd.prof]["manual"].size() == 2) {
        lo = ceilf(profs[wd.prof]["manual"][0] | 5.0f);
        hi = floorf(profs[wd.prof]["manual"][1] | 14.0f);
      }
      for (float v = lo; v <= hi + 0.01f; v += 1.0f)
        wiz_row(L("Stopnja ", "Shade ") + fmt_shade(v), (int)lroundf(v * 2), fabsf(v - wd.shade) < 0.01f ? COL_ACCENT : COL_TEXT);
      wiz_row(L("Brez stopnje (temno stanje ni ocenjeno)", "No shade (the dark state is not rated)"), 0, COL_TEXT2);
      wiz_list(L("5/7 Stopnja", "5/7 Shade"));
      break;
    }
    case W_PREP: {
      const String sh = wd.shade > 0 ? fmt_shade(wd.shade) : String("-");
      wiz_row(L("Maska ima sobno temperaturo", "Helmet at room temperature"), -1);
      wiz_row(L("Na maski stopnja ", "Helmet set to shade ") + sh + L(", samodejna izklopljena", ", auto shade off"), -1);
      wiz_row(L("Način varjenja (ne brušenje), maska vklopljena", "Welding mode (not grinding), helmet on"), -1);
      wiz_row(L("Maska na glavi, nos na notranji leči", "Helmet on the head, nose on the inner lens"), -1);
      wiz_row(L("Stojalo k maski, cevka na zunanji leči", "Stand to the helmet, tube on the outer lens"), -1);
      wiz_row(L("Začni test →", "Start the test →"), 1, COL_ACCENT);
      wiz_list(L("6/7 Priprava", "6/7 Preparation"));
      break;
    }
    case W_RESULT: wiz_result(); break;
    default: break;
  }
}

void wiz_begin() {
  live_stop();
  wd = WizData();
  wiz_go(W_MAKER);
}

void wiz_back() {
  switch (wiz) {
    case W_MAKER: case W_RESULT: case W_OFF: wiz_end(); break;
    case W_MAKER_KB: wiz_go(W_MAKER); break;
    case W_MODEL: wiz_go(W_MAKER); break;
    case W_MODEL_KB: wiz_go(wd.custom_maker ? W_MAKER_KB : W_MODEL); break;
    case W_SN: wiz_go(wd.custom_model ? W_MODEL_KB : W_MODEL); break;
    case W_OWNER: wiz_go(W_SN); break;
    case W_SHADE: wiz_go(W_OWNER); break;
    case W_PREP: wiz_go(W_SHADE); break;
    default: break;
  }
}

void wiz_list_touch(uint8_t id) {
  if (id == 1) {
    wiz_back();
    return;
  }
  if (id == 2 || id == 3) {
    wiz_page += id == 3 ? 1 : -1;
    wiz_fill();
    return;
  }
  if (id < 5 || id >= 5 + PROF_ROWS) return;
  const int e = wiz_page * PROF_ROWS + (id - 5);
  if (e >= (int)wiz_items.size()) return;
  const int ref = wiz_ref[e];
  switch (wiz) {
    case W_MAKER:
      if (ref < 0) {
        wd.custom_maker = wd.custom_model = true;
        wd.prof = -1;
        wiz_go(W_MAKER_KB);
      } else {
        if (!wd.maker.equalsIgnoreCase(wiz_items[e])) wd.prof = -1;
        wd.maker = wiz_items[e];
        wd.custom_maker = false;
        wiz_go(W_MODEL);
      }
      break;
    case W_MODEL:
      if (ref < 0) {
        wd.custom_model = true;
        wd.prof = -1;
        wiz_go(W_MODEL_KB);
      } else {
        JsonDocument p;
        mask::profiles(p);
        wd.prof = ref;
        wd.model = (const char*)(p[ref]["model"] | "");
        wd.custom_model = false;
        wiz_go(W_SN);
      }
      break;
    case W_SHADE:
      wd.shade = ref / 2.0f;
      wiz_go(W_PREP);
      break;
    case W_PREP:
      if (ref == 1) wiz_run();
      break;
    case W_RESULT:
      if (ref == 1) wiz_run();
      else if (ref == 2) wiz_go(W_PREP);
      else if (ref == 3 || ref == 4) wiz_end();
      else if (ref == 5) {  // the same model again: serial number, customer stays
        wd.sn = "";
        wiz_go(W_SN);
      } else if (ref == 6) {
        wiz_begin();
      }
      break;
    default: break;
  }
}

// keyboard page: 1 = cancel, 2 = OK (the text comes back with "get kIn.txt")
void wiz_kb_touch(uint8_t id) {
  if (wiz == W_OFF) {
    show_main();
    return;
  }
  if (id == 1) {
    wiz_back();
    return;
  }
  if (id != 2) return;
  nex.get_txt("kIn", [](bool ok, const String& got) {
    if (!ok) return;
    String s = got;
    s.trim();
    switch (wiz) {
      case W_MAKER_KB:
        if (!s.length()) return;
        wd.maker = s;
        wiz_go(W_MODEL_KB);
        break;
      case W_MODEL_KB:
        if (!s.length()) return;
        wd.model = s;
        wiz_go(W_SN);
        break;
      case W_SN:
        if (s != wd.sn) wd.owner = "";  // another mask: look its customer up again
        wd.sn = s;
        wiz_go(W_OWNER);
        break;
      case W_OWNER:
        wd.owner = s;
        wiz_go(W_SHADE);
        break;
      default: break;
    }
  });
}

void on_touch(uint8_t page, uint8_t id) {
  if (page == P_KBD) {
    wiz_kb_touch(id);
    return;
  }
  if (page == P_MAIN) {
    if (id == 15) wiz_begin();  // bWiz
    else if (id == 6) start_measure();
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
      status(L("Kalibracija: odstrani masko ...", "Calibration: remove the helmet ..."));
      if (!measure_cmd("calibrate")) status(busy_text());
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
    if (list_wiz) wiz_list_touch(id);
    else profiles_touch(id);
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

void send_lang() { nex.cmd("main.vLang.val=" + String(disp_lang)); }

// The current page once more after a language change: entering it runs its preinit, which picks the background
// pictures by main.vLang; then its texts in the new language.
void redraw() {
  switch (nex.current_page()) {
    case P_MAIN: show_main(); break;
    case P_SETTINGS:  // its numbers and cEts are global and keep what was typed; only the WiFi line is ours
      nex.page(P_SETTINGS);
      nex.text("tWifi", wifi_line());
      break;
    case P_WIFI:
      nex.page(P_WIFI);
      wifi_sig = "";
      fill_wifi();
      break;
    case P_HISTORY:
      nex.page(P_HISTORY);
      fill_history();
      break;
    case P_MASK:
      nex.page(P_MASK);
      fill_mask_page();
      break;
    case P_PROFILES:
      nex.page(P_PROFILES);
      if (list_wiz) {  // a wizard list: its rows again, on the same screen
        const int pg = wiz_page;
        wiz_go(wiz);
        if (pg) {
          wiz_page = pg;
          wiz_fill();
        }
      } else {
        nex.text("tTitle", L("Profil maske", "Helmet profile"));
        fill_profiles();
      }
      break;
    case P_KBD:  // a wizard text step: keep what was typed but not confirmed yet
      if (wiz == W_OFF) {
        show_main();
        break;
      }
      nex.get_txt("kIn", [](bool ok, const String& typed) {
        if (nex.current_page() != P_KBD || wiz == W_OFF) return;
        wiz_go(wiz);
        if (ok) nex.text("kIn", typed);
      });
      break;
    default: break;  // the numpad: the Nextion fills it; the page opened next picks the language up
  }
}

// brightness, sleep timer, wake on touch and the language: the display forgets them when it restarts
void apply_display() {
  nex.cmd("dim=" + String(disp_dim));
  nex.cmd("thsp=" + String(disp_sleep));  // 0 = never; the display accepts 3..65535 s
  nex.cmd("thup=1");                       // a touch wakes it (that touch presses nothing, see Nextion::frame)
  send_lang();
}

// the display is awake again (a touch, or START woke it): redraw what it may have missed
void woke() {
  if (lang_redraw) {  // the language changed while it slept
    lang_redraw = false;
    send_lang();
    redraw();
  } else if (nex.current_page() == P_MAIN) {
    show_main();
  }
}

void on_display(uint8_t code) {
  if (code == 0x88) {  // the display restarted on its own (e.g. a dip of the power bank)
    apply_display();
    lang_redraw = false;
    show_main();  // it starts on page 0, before vLang is set again: enter it once more, whatever page we thought it on
  } else if (code == 0x87) {
    woke();
  }
}
}  // namespace

void begin() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // history times; NTP sets the same zone
  tzset();
  Preferences p;
  p.begin("ui", true);
  limit_us = p.getUInt("lim", 0);
  disp_dim = constrain(p.getInt("dim", 100), 10, 100);
  disp_sleep = constrain(p.getInt("sleep", 0), 0, 65535);
  disp_lang = p.getUChar("lang", 1) ? 1 : 0;
  p.end();
  nex.begin(on_touch);
  nex.on_event(on_display);
  apply_display();
  nex.page(P_MAIN);  // nex.begin opened it before vLang was set: again, so its preinit picks the language
  show_mode();
  status(L("Zagon ...", "Starting ..."));
}

void set_display(int dim, int sleep_s, int lang) {
  if (sleep_s >= 0) disp_new_sleep = sleep_s == 0 ? 0 : constrain(sleep_s, 3, 65535);
  if (dim >= 0) disp_new_dim = constrain(dim, 10, 100);
  if (lang >= 0) disp_new_lang = lang ? 1 : 0;
}

void display_json(JsonDocument& out) {
  out["dim"] = disp_dim;
  out["sleep_s"] = disp_sleep;
  out["lang"] = disp_lang ? "en" : "sl";
  out["asleep"] = nex.asleep();
  JsonArray rx = out["rx"].to<JsonArray>();
  for (const auto& it : nex.rx_log()) rx.add(it.n > 1 ? it.s + "x" + String(it.n) : it.s);
}

void loop() {
  nex.loop();
  // from the web page
  const int new_dim = disp_new_dim.exchange(-1), new_sleep = disp_new_sleep.exchange(-1);
  const int new_lang = disp_new_lang.exchange(-1);
  if (new_dim >= 0 || new_sleep >= 0) {
    if (new_dim >= 0) disp_dim = new_dim;
    if (new_sleep >= 0) disp_sleep = new_sleep;
    apply_display();
    disp_save_at = millis() + 3000;
  }
  if (new_lang >= 0 && new_lang != disp_lang) {
    disp_lang = new_lang;
    send_lang();
    if (nex.asleep()) lang_redraw = true;  // redrawn when it wakes
    else redraw();
    disp_save_at = millis() + 3000;
  }
  if (disp_save_at && (int32_t)(millis() - disp_save_at) >= 0 && !pico.busy()) {
    disp_save_at = 0;
    Preferences p;
    p.begin("ui", false);
    p.putInt("dim", disp_dim);
    p.putInt("sleep", disp_sleep);
    p.putUChar("lang", disp_lang);
    p.end();
  }
  static uint32_t next_second = 0;
  if ((int32_t)(millis() - next_second) >= 0) {
    next_second = millis() + 1000;
    if (nex.current_page() == P_WIFI) fill_wifi();
    if (nex.current_page() == P_MASK && mask::version() != mask_shown) fill_mask_page();  // changed on the web page
    if (nex.current_page() == P_MAIN && mask::version() != mask_head_shown) draw_mask_head();
    if (nex.current_page() == P_PROFILES && !list_wiz && mask::version() != prof_shown) fill_profiles();
    update_icons();
  }
  if (live_on && (int32_t)(millis() - live_keep_at) >= 0) live_send(false);
  if ((int32_t)(millis() - next_temp) >= 0 && nex.current_page() == P_MAIN) {
    next_temp = millis() + 3000;
    String s = L("Kaseta ", "Cassette ") + fmt(ntc_c, 1, " °C");
    if (isfinite(ambient.celsius())) s += L("  okolica ", "  ambient ") + fmt(ambient.celsius(), 1, " °C");
    if (isfinite(ambient.humidity())) s += " " + fmt(ambient.humidity(), 0, " %");
    nex.text("tTemp", s);
  }
}

void on_pico_event(JsonDocument& ev) {
  const char* e = ev["ev"] | "";
  if (!strcmp(e, "button") && nex.asleep()) {  // START on the tester: someone is there, show what it does
    nex.wake();
    woke();
  }
  if (!strcmp(e, "hello") || !strcmp(e, "pong")) {
    if (!had_error) status(idle_text());
  } else if (!strcmp(e, "busy")) {
    status(L("Merim ...", "Measuring ..."));
  } else if (!strcmp(e, "progress")) {
    status(L("Merim ", "Measuring ") + String((int)(ev["run"] | 0)) + "/" + String((int)(ev["of"] | 0)));
  } else if (!strcmp(e, "step")) {
    status(L("Prag: ", "Threshold: ") + fmt(ev["ma"] | NAN, 1, " mA") +
           ((ev["dark"] | false) ? L(" zatemni", " darkens") : L(" ne zatemni", " does not darken")));
  } else if (!strcmp(e, "result")) {
    last.set(ev);
    have_last = true;
    full_view = false;
    if (nex.current_page() == P_MAIN) show_result(last);
  } else if (!strcmp(e, "error")) {
    had_error = true;
    status(err_text(ev["code"] | "", ev["msg"] | "", L("Napaka", "Error")));
    if (wiz == W_RUN) {
      wiz_err = true;
      wiz_err_code = (const char*)(ev["code"] | "");
      wiz_err_msg = (const char*)(ev["msg"] | "");
    }
  } else if (!strcmp(e, "calibrated")) {
    iopen_na = ev["iopen_na"] | NAN;
    status(L("Kalibrirano: brez maske ", "Calibrated: no helmet ") + fmt((float)(ev["iopen_na"] | NAN) / 1000.0f, 1, " µA"));
  } else if (!strcmp(e, "light")) {
    status(L("Svetloba ", "Light ") + fmt((float)(ev["i_l_na"] | NAN) / 1000.0f, 1, " µA") + L(", obseg ", ", range ") +
           String((const char*)(ev["range"] | "")));
  } else if (!strcmp(e, "status")) {
    ntc_c = ev["ntc_c"] | NAN;
    iopen_na = (ev["cal"] | false) ? (float)(ev["iopen_na"] | NAN) : NAN;
  } else if (!strcmp(e, "done")) {
    if (!had_error) status(idle_text());
    if (wiz == W_RUN) wiz_go(W_RESULT);
  } else if (!strcmp(e, "live")) {  // also when the web page started it
    if (mode == LIVE && nex.current_page() == P_MAIN) live_show(ev);
  } else if (!strcmp(e, "live_end")) {
    live_on = false;
    if (mode == LIVE && nex.current_page() == P_MAIN) status(L("Ustavljeno · Meri = začni", "Stopped · Start = measure"));
  }
}

void on_saved(uint32_t id) { (void)id; }

void notice(const String& sl, const String& en) { status(disp_lang ? en : sl); }

uint32_t ts_limit() { return limit_us; }

void refresh() {
  nex.reinit();
  apply_display();
  lang_redraw = false;
  show_main();
}
}  // namespace ui
