#include "ui.h"
#include <memory>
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

Mode mode = DARKEN;
bool had_error = false;
uint32_t next_temp = 0;
float ntc_c = NAN;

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

void status(const String& s) { nex.text("tStat", s); }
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

void show_result(JsonDocument& r) {
  const char* type = r["type"] | "";
  if (!strcmp(type, "darken")) {
    JsonVariantConst st = r["stats"];
    nex.text("tTs", "t_s " + fmt_pm(st["ts"], 1, " µs"));
    nex.text("t3x", "3× temno " + fmt_pm(st["t3x"], 1, " µs"));
    const float din_l = r["din_l"] | NAN, din_d = r["din_d"] | NAN;
    if (isfinite(din_l)) nex.text("tDin", "DIN " + fmt(din_l, 1) + " → " + fmt(din_d, 1));
    else nex.text("tDin", "ΔDIN " + fmt(7.0f / 3.0f * (float)(st["d_od"][0] | NAN), 1) + " (brez kalibracije)");
    const float t3 = st["t3x"][0] | NAN;
    float t_max = isfinite(t3) ? fmaxf(60.0f, 3.0f * t3) : 3000.0f;
    const float marks[] = {0.0f, t3};
    draw_graph(-0.1f * t_max, t_max, din_l, marks, 2, false);
  } else if (!strcmp(type, "open")) {
    nex.text("tTs", "50 % po " + fmt((float)(r["t_open50"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("t3x", "90 % po " + fmt((float)(r["t_open90"] | NAN) / 1000.0f, 1, " ms"));
    nex.text("tDin", "začetek " + fmt((float)(r["t_open_start"] | NAN) / 1000.0f, 1, " ms"));
    float t_end = 0;
    for (const auto& p : store.curve) t_end = fmaxf(t_end, p.t10 * 0.1f);
    const float marks[] = {0.0f, r["t_open50"] | NAN, r["t_open90"] | NAN};
    draw_graph(-100000.0f, t_end, NAN, marks, 3, true);
  } else if (!strcmp(type, "threshold")) {
    nex.text("tTs", "Prag " + fmt(r["thr_ma"] | NAN, 1, " mA"));
    nex.text("t3x", String((const char*)(r["note"] | "")));
    nex.text("tDin", "utripanje " + String((int)(r["mod_hz"] | 0)) + " Hz");
    clear_graph();
  }
  ntc_c = r["ntc_c"] | ntc_c;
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

// read the five numbers one after another, then send them to the Pico
void save_settings() {
  struct Vals { int32_t ir = 150, hz = 1000, duty = 50, reps = 1, ets = 1; };
  auto v = std::make_shared<Vals>();
  nex.get_val("nIr", [v](bool ok, int32_t x) { if (ok) v->ir = x; });
  nex.get_val("nHz", [v](bool ok, int32_t x) { if (ok) v->hz = x; });
  nex.get_val("nDuty", [v](bool ok, int32_t x) { if (ok) v->duty = x; });
  nex.get_val("nReps", [v](bool ok, int32_t x) { if (ok) v->reps = x; });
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
    nex.page(0);
    show_mode();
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
  if (page == 0) {
    if (id == 6) start_measure();
    else if (id == 7) {
      mode = (Mode)((mode + 1) % 3);
      show_mode();
      pico.send((String("{\"cmd\":\"config\",\"btn\":\"") + MODE_CMD[mode] + "\"}").c_str());
    } else if (id == 8) {
      nex.page(1);
      fill_settings();
    }
  } else if (page == 1) {
    if (id == 6) save_settings();
    else if (id == 7) {
      nex.page(0);
      show_mode();
      status("Kalibracija: odstrani masko ...");
      send_cmd("calibrate");
    } else if (id == 8) {  // tWifi row
      nex.page(3);
      wifi_sig = "";
      fill_wifi();
    } else if (id == 9) {
      nex.page(0);
      show_mode();
    }
  } else if (page == 3) {
    if (id == 1) {  // back: the numbers on settings are global, only the WiFi line changes
      nex.page(1);
      nex.text("tWifi", wifi_line());
    } else if (id == 2) {  // cAp
      net::set_ap(!net::ap_active());
      wifi_sig = "";
      fill_wifi();
    }
  }
}
}  // namespace

void begin() {
  nex.begin(on_touch);
  show_mode();
  status("Zagon ...");
}

void loop() {
  nex.loop();
  static uint32_t next_wifi = 0;
  if (nex.current_page() == 3 && (int32_t)(millis() - next_wifi) >= 0) {
    next_wifi = millis() + 1000;
    fill_wifi();
  }
  if ((int32_t)(millis() - next_temp) >= 0 && nex.current_page() == 0) {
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
    if (!had_error) status("Pripravljen");
  } else if (!strcmp(e, "busy")) {
    status("Merim ...");
  } else if (!strcmp(e, "progress")) {
    status("Merim " + String((int)(ev["run"] | 0)) + "/" + String((int)(ev["of"] | 0)));
  } else if (!strcmp(e, "step")) {
    status("Prag: " + fmt(ev["ma"] | NAN, 1, " mA") + ((ev["dark"] | false) ? " zatemni" : " ne zatemni"));
  } else if (!strcmp(e, "result")) {
    if (nex.current_page() == 0) show_result(ev);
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
    if (!had_error) status("Pripravljen");
  }
}

void on_saved(uint32_t id) { (void)id; }
}  // namespace ui
