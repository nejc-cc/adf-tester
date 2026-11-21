#pragma once
#include <ArduinoJson.h>
#include <stdint.h>

// One JSON object per line, written to the ESP32 link (Serial1) and, when a terminal is open, to USB.
namespace out {
void begin(const char* ev);  // {"ev":"<ev>"
void key(const char* k);     // ,"k":
void str(const char* k, const char* v);
void num(const char* k, int32_t v);
void fnum(const char* k, float v, int decimals);  // NAN -> null
void boolean(const char* k, bool v);
void raw(const char* s);     // verbatim
void rawf(float v, int decimals);
void rawi(int32_t v);
void end();                  // }\n
void error(const char* code, const char* msg);
}  // namespace out

// Curve streaming in chunks of up to 200 points.
// part: nullptr for a plain curve, "open" for the opening of a combined test (the darkening has none)
void curve_begin(uint8_t run, const char* part = nullptr);
void curve_point(float t_us, float r, char ch);
void curve_end();

void proto_begin();
// Returns true and fills doc when a complete command line arrived (from either port).
bool proto_poll(JsonDocument& doc);
