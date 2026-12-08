#pragma once
#include <ESPAsyncWebServer.h>
#include <vector>

// Reports by e-mail over SMTP (firmware/README.md, "E-pošta"). The browser makes the PDF / CSV and posts them with
// the chosen recipients; a background task sends them, the result goes to the web socket as {"ev":"mail",...}.
// SMTP settings and the recipient list come from the SD card at start (smtp.txt, prejemniki.txt): they are kept
// in NVS and the files are overwritten and deleted. The web UI shows the settings but never the password.
namespace mail {
void begin();  // after store.begin() (the card is mounted there)
void routes(AsyncWebServer& server);
void loop();  // reports a finished send to the browsers
// The non-comment lines of <prefix>*.txt in the card's root; the file is then overwritten with zeros and deleted
// (also used for ha.txt). False when there is no such file.
bool take_card_file(const char* prefix, std::vector<String>& lines);
}  // namespace mail
