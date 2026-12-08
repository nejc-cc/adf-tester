#include "mail.h"
#include <ArduinoJson.h>
#include <NetworkClientSecure.h>
#include <algorithm>
#include <Preferences.h>
#include <SD.h>
#include <atomic>
#include <esp_random.h>
#include <time.h>
#include <vector>
#include "mail_ca.h"
#include "pico_link.h"
#include "store.h"
#include "web.h"

namespace mail {
namespace {
// files in the card's root whose name starts with these and ends in .txt ("smtp.txt", but also "smtp.txt.txt" from
// Windows with hidden extensions)
constexpr const char* SMTP_FILE = "smtp";
constexpr const char* RCPT_FILE = "prejemniki";
constexpr size_t MAX_FILE = 4096;           // a settings file on the card
constexpr size_t MAX_RCPT = 10;
constexpr size_t MAX_ATT = 8;
constexpr size_t MAX_UPLOAD = 1536 * 1024;  // attachments of one message, in PSRAM
constexpr uint32_t REPLY_MS = 20000;

struct Settings {
  String host, user, pass, from;
  uint16_t port = 465;
  std::vector<String> to;
};
Settings cfg;
String loaded;  // what this start took from the card

// ------------------------------------------------------------------ settings from the card
void split_lines(const String& all, std::vector<String>& lines) {
  int s = 0;
  while (s < (int)all.length()) {
    int e = all.indexOf('\n', s);
    if (e < 0) e = all.length();
    String l = all.substring(s, e);
    l.trim();
    if (l.length() && l[0] != '#') lines.push_back(l);
    s = e + 1;
  }
}

// The lines of a text file in the card's root; the file is then overwritten with zeros (the password must not stay
// in the card's free space) and deleted.
String find_txt(const char* prefix) {
  File root = SD.open("/");
  if (!root) return String();
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String n = f.name();
    n.toLowerCase();
    if (!f.isDirectory() && n.startsWith(prefix) && n.endsWith(".txt")) return f.path();
  }
  return String();
}

// names of the .txt files in the card's root (shown in the settings, to spot a misnamed file)
String card_txt;
void list_txt() {
  File root = SD.open("/");
  if (!root) return;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String n = f.name();
    String l = n;
    l.toLowerCase();
    if (!f.isDirectory() && l.endsWith(".txt")) card_txt += (card_txt.length() ? ", " : "") + n;
  }
}

bool take_file(const char* prefix, std::vector<String>& lines) {
  if (!store.on_card()) return false;
  const String path = find_txt(prefix);
  if (!path.length()) return false;
  File f = SD.open(path, "r");
  if (!f) return false;
  const size_t size = f.size();
  String all = size <= MAX_FILE ? f.readString() : String();
  f.close();
  if (all.startsWith("\xEF\xBB\xBF")) all.remove(0, 3);  // UTF-8 BOM from Notepad
  if (all.length() >= 2 && (uint8_t)all[0] == 0xFF && (uint8_t)all[1] == 0xFE) {  // UTF-16 ("Unicode"): ASCII part
    String a;
    for (size_t i = 2; i < all.length(); i += 2) a += all[i];
    all = a;
  }
  split_lines(all, lines);
  File w = SD.open(path, "r+");
  if (w) {
    uint8_t zero[256] = {};
    for (size_t i = 0; i < size; i += sizeof zero) w.write(zero, min(sizeof zero, size - i));
    w.close();
  }
  SD.remove(path);
  return true;
}

void note_loaded(const String& s) { loaded += (loaded.length() ? "; " : "") + s; }

// smtp.txt: key=value lines (host, port, user, pass, from); keys that are missing keep their stored value
void apply_smtp(const std::vector<String>& lines) {
  Preferences p;
  p.begin("mail", false);
  String got;
  for (const String& l : lines) {
    const int eq = l.indexOf('=');
    if (eq < 1) continue;
    String k = l.substring(0, eq), v = l.substring(eq + 1);
    k.trim();
    k.toLowerCase();
    v.trim();
    const char* key = k == "host" || k == "server" ? "host"
                      : k == "user" || k == "username" || k == "login" ? "user"
                      : k == "pass" || k == "password" ? "pass"
                      : k == "from" ? "from"
                      : k == "port" ? "port"
                      : nullptr;
    if (!key) continue;
    if (!strcmp(key, "port")) {
      const long n = v.toInt();
      if (n < 1 || n > 65535) continue;
      p.putUShort("port", (uint16_t)n);
    } else {
      p.putString(key, v);
    }
    got += String(got.length() ? ", " : "") + key;
  }
  p.end();
  note_loaded("smtp.txt (" + (got.length() ? got : String("brez veljavnih vrstic")) + ")");
}

// prejemniki.txt: one address per line ("a@b.si" or "Ime <a@b.si>"); replaces the whole list
void apply_rcpt(const std::vector<String>& lines) {
  String to;
  size_t n = 0;
  for (const String& l : lines) {
    if (l.indexOf('@') < 1 || n >= MAX_RCPT) continue;
    to += l + "\n";
    n++;
  }
  Preferences p;
  p.begin("mail", false);
  p.putString("to", to);
  p.end();
  note_loaded("prejemniki.txt (" + String(n) + ")");
}

void load_settings() {
  Preferences p;
  p.begin("mail", true);
  auto get = [&](const char* k) { return p.isKey(k) ? p.getString(k, "") : String(); };
  cfg.host = get("host");
  cfg.user = get("user");
  cfg.pass = get("pass");
  cfg.from = get("from");
  cfg.port = p.isKey("port") ? p.getUShort("port", 465) : 465;
  const String to = get("to");
  p.end();
  cfg.to.clear();
  std::vector<String> lines;
  split_lines(to, lines);
  for (const String& l : lines) cfg.to.push_back(l);
}

// ------------------------------------------------------------------ message pieces
const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void b64_append(String& out, const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
    out += B64[v >> 18 & 63];
    out += B64[v >> 12 & 63];
    out += i + 1 < n ? B64[v >> 6 & 63] : '=';
    out += i + 2 < n ? B64[v & 63] : '=';
  }
}

// base64 in 76-character lines with CRLF; n input bytes -> returns the output length
size_t b64_lines(const uint8_t* d, size_t n, char* out) {
  char* o = out;
  for (size_t i = 0; i < n; i += 57) {
    const size_t m = min((size_t)57, n - i);
    for (size_t k = 0; k < m; k += 3) {
      const uint8_t* p = d + i + k;
      const uint32_t v = (uint32_t)p[0] << 16 | (k + 1 < m ? (uint32_t)p[1] << 8 : 0) | (k + 2 < m ? p[2] : 0);
      *o++ = B64[v >> 18 & 63];
      *o++ = B64[v >> 12 & 63];
      *o++ = k + 1 < m ? B64[v >> 6 & 63] : '=';
      *o++ = k + 2 < m ? B64[v & 63] : '=';
    }
    *o++ = '\r';
    *o++ = '\n';
  }
  return o - out;
}

bool is_ascii(const String& s) {
  for (size_t i = 0; i < s.length(); i++)
    if ((uint8_t)s[i] >= 0x80 || (uint8_t)s[i] < 0x20) return false;
  return true;
}

// RFC 2047 encoded words (UTF-8, base64), at most 45 bytes each, never splitting a character
String encode_header(const String& s) {
  if (is_ascii(s)) return s;
  String out;
  const size_t n = s.length();
  size_t i = 0;
  while (i < n) {
    size_t j = min(n, i + 45);
    while (j < n && j > i + 1 && ((uint8_t)s[j] & 0xC0) == 0x80) j--;
    if (out.length()) out += "\r\n ";
    out += "=?UTF-8?B?";
    b64_append(out, (const uint8_t*)s.c_str() + i, j - i);
    out += "?=";
    i = j;
  }
  return out;
}

String addr_of(const String& s) {
  const int a = s.indexOf('<'), b = s.indexOf('>', a + 1);
  String r = a >= 0 && b > a ? s.substring(a + 1, b) : s;
  r.trim();
  return r;
}

// "Name <a@b>" with a non-ASCII name encoded
String mailbox(const String& s) {
  const int a = s.indexOf('<');
  if (a <= 0) return s;
  String name = s.substring(0, a);
  name.trim();
  return encode_header(name) + " <" + addr_of(s) + ">";
}

// Attachment names come from the browser in UTF-8 ("Stranka, model, SN, zatemnitev 199.pdf"): characters that are
// not allowed in file names become spaces, the rest stays; at most 200 bytes, the extension kept, no character split
String clean_name(const String& n) {
  String o;
  for (size_t i = 0; i < n.length(); i++) {
    const uint8_t c = n[i];
    if (c < 0x20 || strchr("\"\\/:*?<>|", c)) {
      if (o.length() && !o.endsWith(" ")) o += ' ';
    } else {
      o += (char)c;
    }
  }
  o.trim();
  if (o.length() > 200) {
    const int dot = o.lastIndexOf('.');
    const String ext = dot > 0 && o.length() - dot <= 6 ? o.substring(dot) : String();
    size_t j = 200 - ext.length();
    while (j > 0 && ((uint8_t)o[j] & 0xC0) == 0x80) j--;
    o = o.substring(0, j) + ext;
  }
  return o.length() ? o : String("priloga");
}

// the same name in ASCII for mail programs that do not read the UTF-8 one: č -> c, š -> s, ž -> z ..., others _
String ascii_name(const String& n) {
  static const struct {
    uint16_t cp;
    char a;
  } MAP[] = {{0x10C, 'C'}, {0x10D, 'c'}, {0x106, 'C'}, {0x107, 'c'}, {0x160, 'S'}, {0x161, 's'}, {0x17D, 'Z'},
             {0x17E, 'z'}, {0x110, 'D'}, {0x111, 'd'}, {0xC4, 'A'}, {0xE4, 'a'}, {0xD6, 'O'}, {0xF6, 'o'},
             {0xDC, 'U'}, {0xFC, 'u'}, {0xB5, 'u'}};
  String o;
  for (size_t i = 0; i < n.length();) {
    const uint8_t c = n[i];
    if (c < 0x80) {
      o += (char)c;
      i++;
      continue;
    }
    const size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    uint32_t cp = len == 4 ? c & 0x07 : len == 3 ? c & 0x0F : c & 0x1F;
    for (size_t k = 1; k < len && i + k < n.length(); k++) cp = cp << 6 | ((uint8_t)n[i + k] & 0x3F);
    char a = '_';
    for (const auto& m : MAP)
      if (m.cp == cp) a = m.a;
    o += a;
    i += len;
  }
  return o;
}

// RFC 2231 value (filename*=UTF-8''...): letters, digits and a few signs stay, the rest becomes %XX
String pct_name(const String& n) {
  String o;
  for (size_t i = 0; i < n.length(); i++) {
    const uint8_t c = n[i];
    if (isalnum(c) || strchr("!#$&+-.^_`|~", c)) {
      o += (char)c;
    } else {
      char b[4];
      snprintf(b, sizeof b, "%%%02X", c);
      o += b;
    }
  }
  return o;
}

const char* mime_of(const String& name) {
  String l = name;
  l.toLowerCase();
  if (l.endsWith(".pdf")) return "application/pdf";
  if (l.endsWith(".csv")) return "text/csv; charset=UTF-8";
  if (l.endsWith(".xlsx")) return "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet";
  if (l.endsWith(".zip")) return "application/zip";
  if (l.endsWith(".txt")) return "text/plain; charset=UTF-8";
  return "application/octet-stream";
}

// ------------------------------------------------------------------ the job (one at a time)
struct Att {
  String name;
  size_t off = 0, len = 0;
};
struct Job {
  std::vector<String> to;
  String subject, text;
  std::vector<Att> att;
  uint8_t* arena = nullptr;  // all attachments, back to back (PSRAM)
  size_t cap = 0, used = 0;
  bool bad = false;
  AsyncWebServerRequest* owner = nullptr;  // the request whose files are in the arena
};
Job job;
std::atomic<bool> busy{false};
std::atomic<bool> finished{false};
bool done_ok = false;
String done_msg;
bool last_ok = false;
String last_msg;
uint32_t last_time = 0;

void reset_upload() {
  free(job.arena);
  job.arena = nullptr;
  job.att.clear();
  job.cap = job.used = 0;
  job.bad = false;
  job.owner = nullptr;
}

// ------------------------------------------------------------------ SMTP
struct Smtp {
  NetworkClientSecure c;
  String last;  // the server's last reply line (never contains the password)

  bool write(const uint8_t* d, size_t n) {
    size_t off = 0;
    uint32_t t0 = millis();
    while (off < n) {
      const size_t w = c.write(d + off, n - off);
      if (w) {
        off += w;
        t0 = millis();
      } else if (!c.connected() || millis() - t0 > REPLY_MS) {
        return false;
      } else {
        delay(2);
      }
    }
    return true;
  }
  bool line(const String& s) {
    const String l = s + "\r\n";
    return write((const uint8_t*)l.c_str(), l.length());
  }
  int reply() {
    String ln;
    const uint32_t t0 = millis();
    while (millis() - t0 < REPLY_MS) {
      while (c.available()) {
        const char ch = c.read();
        if (ch != '\n') {
          if (ln.length() < 300) ln += ch;
          continue;
        }
        ln.trim();
        last = ln;
        if (ln.length() >= 4 && ln[3] == '-') {  // more lines follow (EHLO)
          ln = "";
          continue;
        }
        return ln.substring(0, 3).toInt();
      }
      if (!c.connected()) break;
      delay(5);
    }
    last = "brez odgovora";
    return -1;
  }
  bool cmd(const String& s, int want, int want2 = 0) {
    if (!line(s)) return false;
    const int r = reply();
    return r == want || (want2 && r == want2);
  }
  String tls_error() {
    char e[120] = "";
    c.lastError(e, sizeof e);
    return e;
  }
};

bool send(String& msg) {
  if (!cfg.host.length() || !cfg.user.length() || !cfg.pass.length() || !cfg.from.length()) {
    msg = "Nastavitve SMTP niso popolne: na kartico SD daj smtp.txt in ponovno zaženi tester.";
    return false;
  }
  Smtp s;
  s.c.setCACert(MAIL_ROOT_CA);
  s.c.setHandshakeTimeout(20);  // s
  s.c.setTimeout(REPLY_MS);
  const bool implicit_tls = cfg.port == 465;  // other ports: plain start, then STARTTLS (never AUTH without TLS)
  if (!implicit_tls) s.c.setPlainStart();
  if (!s.c.connect(cfg.host.c_str(), cfg.port, 15000)) {
    msg = "Ni povezave s " + cfg.host + ":" + String(cfg.port) + " (" + s.tls_error() + ").";
    return false;
  }
  const String host = "adf-tester";
  bool ok = s.reply() == 220 && s.cmd("EHLO " + host, 250);
  if (ok && !implicit_tls) {
    ok = s.cmd("STARTTLS", 220);
    if (ok && !s.c.startTLS()) {
      msg = "TLS ni uspel (" + s.tls_error() + ").";
      return false;
    }
    ok = ok && s.cmd("EHLO " + host, 250);
  }
  if (!ok) {
    msg = "Strežnik ne sprejme povezave: " + s.last;
    s.c.stop();
    return false;
  }
  // AUTH PLAIN: base64("\0user\0password")
  {
    std::vector<uint8_t> raw;
    raw.push_back(0);
    raw.insert(raw.end(), cfg.user.c_str(), cfg.user.c_str() + cfg.user.length());
    raw.push_back(0);
    raw.insert(raw.end(), cfg.pass.c_str(), cfg.pass.c_str() + cfg.pass.length());
    String auth = "AUTH PLAIN ";
    b64_append(auth, raw.data(), raw.size());
    std::fill(raw.begin(), raw.end(), 0);
    ok = s.cmd(auth, 235);
    auth = String();
  }
  if (!ok) {
    msg = "Prijava ni uspela (uporabnik ali geslo v smtp.txt): " + s.last;
    s.c.stop();
    return false;
  }
  if (!s.cmd("MAIL FROM:<" + addr_of(cfg.from) + ">", 250)) {
    msg = "Strežnik zavrne pošiljatelja " + addr_of(cfg.from) + ": " + s.last;
    s.c.stop();
    return false;
  }
  for (const String& t : job.to) {
    if (!s.cmd("RCPT TO:<" + addr_of(t) + ">", 250, 251)) {
      msg = "Strežnik zavrne prejemnika " + addr_of(t) + ": " + s.last;
      s.c.stop();
      return false;
    }
  }
  if (!s.cmd("DATA", 354)) {
    msg = "Strežnik ne sprejme sporočila: " + s.last;
    s.c.stop();
    return false;
  }

  const String boundary = "adf-" + String(esp_random(), HEX) + String(esp_random(), HEX);
  String h;
  h.reserve(1024);
  h += "From: " + mailbox(cfg.from) + "\r\n";
  h += "To: ";
  for (size_t i = 0; i < job.to.size(); i++) h += (i ? ",\r\n " : "") + mailbox(job.to[i]);
  h += "\r\nSubject: " + encode_header(job.subject) + "\r\n";
  const time_t now = time(nullptr);
  if (now > 1700000000) {
    struct tm tm;
    gmtime_r(&now, &tm);
    char d[48];
    strftime(d, sizeof d, "%a, %d %b %Y %H:%M:%S +0000", &tm);
    h += "Date: " + String(d) + "\r\n";
  }
  h += "Message-ID: <" + String((uint32_t)now) + "." + String(esp_random(), HEX) + "@adf-tester.local>\r\n";
  h += "MIME-Version: 1.0\r\nX-Mailer: ADF tester\r\n";
  h += "Content-Type: multipart/mixed; boundary=\"" + boundary + "\"\r\n\r\n";
  // the text in CRLF lines, base64
  String text = job.text;
  text.replace("\r\n", "\n");
  text.replace("\n", "\r\n");
  h += "--" + boundary + "\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
  ok = s.write((const uint8_t*)h.c_str(), h.length());
  h = String();
  constexpr size_t BLOCK = 57 * 48;  // input bytes per write: 48 lines
  char* out = (char*)ps_malloc(BLOCK / 57 * 78 + 8);
  ok = ok && out;
  for (size_t i = 0; ok && i < text.length(); i += BLOCK)
    ok = s.write((const uint8_t*)out, b64_lines((const uint8_t*)text.c_str() + i, min(BLOCK, text.length() - i), out));
  for (const Att& a : job.att) {
    if (!ok) break;
    // a name with č, š, ž: RFC 2047 in name= (older Outlook), RFC 2231 in filename*=, ASCII in filename=
    const bool plain = is_ascii(a.name);
    String ah = "--" + boundary + "\r\nContent-Type: " + mime_of(a.name) + "; name=\"" +
                (plain ? a.name : encode_header(a.name)) + "\"\r\nContent-Disposition: attachment; filename=\"" +
                ascii_name(a.name) + "\"" + (plain ? String() : String(";\r\n filename*=UTF-8''") + pct_name(a.name)) +
                "\r\nContent-Transfer-Encoding: base64\r\n";
    ok = s.line(ah);
    for (size_t i = 0; ok && i < a.len; i += BLOCK)
      ok = s.write((const uint8_t*)out, b64_lines(job.arena + a.off + i, min(BLOCK, a.len - i), out));
  }
  free(out);
  ok = ok && s.line("--" + boundary + "--") && s.cmd(".", 250);
  if (!ok) {
    msg = "Pošiljanje se je prekinilo: " + s.last;
    s.c.stop();
    return false;
  }
  s.cmd("QUIT", 221);
  s.c.stop();
  msg = "Poslano: ";
  for (size_t i = 0; i < job.to.size(); i++) msg += (i ? ", " : "") + addr_of(job.to[i]);
  msg += ".";
  return true;
}

void task(void*) {
  String msg;
  const bool ok = send(msg);
  Serial.println("mail: " + msg);
  reset_upload();
  job.text = String();
  done_msg = msg;
  done_ok = ok;
  finished = true;
  busy = false;
  vTaskDelete(nullptr);
}

String status_json() {
  JsonDocument d;
  d["host"] = cfg.host;
  d["port"] = cfg.port;
  d["user"] = cfg.user;
  d["from"] = cfg.from;
  d["pass"] = cfg.pass.length() > 0;
  JsonArray to = d["to"].to<JsonArray>();
  for (const String& t : cfg.to) to.add(t);
  d["card"] = store.on_card();
  if (loaded.length()) d["loaded"] = loaded;
  if (card_txt.length()) d["card_txt"] = card_txt;  // .txt files still in the card's root
  d["busy"] = busy.load();
  if (last_time) {
    d["last"]["ok"] = last_ok;
    d["last"]["msg"] = last_msg;
    d["last"]["time"] = last_time;
  }
  String s;
  serializeJson(d, s);
  return s;
}

String err_json(const char* code) { return String("{\"error\":\"") + code + "\"}"; }
}  // namespace

bool take_card_file(const char* prefix, std::vector<String>& lines) { return take_file(prefix, lines); }

void begin() {
  std::vector<String> lines;
  if (take_file(SMTP_FILE, lines)) apply_smtp(lines);
  lines.clear();
  if (take_file(RCPT_FILE, lines)) apply_rcpt(lines);
  if (store.on_card()) list_txt();
  load_settings();
  if (loaded.length()) Serial.println("mail: from the card: " + loaded);
}

void routes(AsyncWebServer& server) {
  server.on("/api/mail", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "application/json", status_json()); });
  // multipart: to = indices into the recipient list ("0,2"), subject, text, files
  server.on(
      "/api/mail", HTTP_POST,
      [](AsyncWebServerRequest* r) {
        if (busy) return r->send(409, "application/json", err_json("busy"));
        if (job.owner != r) reset_upload();  // no files in this request
        job.owner = nullptr;
        if (job.bad) {
          reset_upload();
          return r->send(413, "application/json", err_json("size"));
        }
        if (pico.busy()) {
          reset_upload();
          return r->send(409, "application/json", err_json("measuring"));
        }
        job.to.clear();
        const String sel = r->hasParam("to", true) ? r->getParam("to", true)->value() : String();
        for (int s = 0; s < (int)sel.length();) {
          int e = sel.indexOf(',', s);
          if (e < 0) e = sel.length();
          const String part = sel.substring(s, e);
          const long i = part.toInt();
          if (part.length() && i >= 0 && i < (long)cfg.to.size() &&
              std::find(job.to.begin(), job.to.end(), cfg.to[i]) == job.to.end())
            job.to.push_back(cfg.to[i]);
          s = e + 1;
        }
        if (job.to.empty()) {
          reset_upload();
          return r->send(400, "application/json", err_json("to"));
        }
        job.subject = r->hasParam("subject", true) ? r->getParam("subject", true)->value().substring(0, 200) : "";
        if (!job.subject.length()) job.subject = "ADF tester";
        job.text = r->hasParam("text", true) ? r->getParam("text", true)->value().substring(0, 16000) : "";
        busy = true;
        if (xTaskCreatePinnedToCore(task, "mail", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
          busy = false;
          reset_upload();
          return r->send(500, "application/json", err_json("task"));
        }
        r->send(202, "application/json", "{}");
      },
      [](AsyncWebServerRequest* r, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
        if (busy) return;  // a message is being sent: its attachments stay
        if (job.owner != r) {  // the first file of this request
          reset_upload();
          job.owner = r;
          job.cap = r->contentLength();  // the multipart body: a little more than the files
          job.bad = !job.cap || job.cap > MAX_UPLOAD || !(job.arena = (uint8_t*)ps_malloc(job.cap));
        }
        if (job.bad) return;
        if (!index) {
          if (job.att.size() >= MAX_ATT) {
            job.bad = true;
            return;
          }
          Att a;
          a.name = clean_name(filename);
          a.off = job.used;
          job.att.push_back(a);
        }
        Att& a = job.att.back();
        if (a.off + index + len > job.cap) {
          job.bad = true;
          return;
        }
        memcpy(job.arena + a.off + index, data, len);
        if (final) {
          a.len = index + len;
          job.used = a.off + a.len;
        }
      });
}

void loop() {
  if (!finished) return;
  finished = false;
  last_ok = done_ok;
  last_msg = done_msg;
  last_time = (uint32_t)time(nullptr);
  JsonDocument d;
  d["ev"] = "mail";
  d["ok"] = last_ok;
  d["msg"] = last_msg;
  String s;
  serializeJson(d, s);
  web::broadcast(s.c_str());
}
}  // namespace mail
