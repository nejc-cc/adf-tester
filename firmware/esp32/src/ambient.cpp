#include "ambient.h"
#include <Wire.h>
#include "pins.h"

Ambient ambient;

namespace {
constexpr uint8_t SHT4X = 0x44;
constexpr uint8_t TMP117 = 0x48;

bool present(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}

uint8_t crc8(const uint8_t* d, int n) {  // Sensirion CRC-8, poly 0x31, init 0xFF
  uint8_t c = 0xFF;
  for (int i = 0; i < n; i++) {
    c ^= d[i];
    for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
  }
  return c;
}
}  // namespace

void Ambient::begin() {
  Wire.begin(pin::I2C_SDA, pin::I2C_SCL, 100000);
  detect();
}

void Ambient::detect() {
  if (present(SHT4X)) {
    kind_ = Kind::Sht4x;
    name_ = "SHT4x";
  } else if (present(TMP117)) {
    kind_ = Kind::Tmp117;
    name_ = "TMP117";
  } else {
    kind_ = Kind::None;
    name_ = "";
  }
}

void Ambient::loop() {
  if ((int32_t)(millis() - next_) < 0) return;
  next_ = millis() + 2000;
  bool ok = false;
  if (kind_ == Kind::Sht4x) ok = read_sht();
  else if (kind_ == Kind::Tmp117) ok = read_tmp();
  if (!ok) {
    c_ = rh_ = NAN;
    detect();  // sensor may have been plugged in later
  }
}

bool Ambient::read_sht() {
  Wire.beginTransmission(SHT4X);
  Wire.write(0xFD);  // high precision
  if (Wire.endTransmission()) return false;
  delay(10);
  uint8_t d[6];
  if (Wire.requestFrom(SHT4X, (uint8_t)6) != 6) return false;
  for (auto& b : d) b = Wire.read();
  if (crc8(d, 2) != d[2] || crc8(d + 3, 2) != d[5]) return false;
  const uint16_t t = (d[0] << 8) | d[1], h = (d[3] << 8) | d[4];
  c_ = -45.0f + 175.0f * t / 65535.0f;
  rh_ = constrain(-6.0f + 125.0f * h / 65535.0f, 0.0f, 100.0f);
  return true;
}

bool Ambient::read_tmp() {
  Wire.beginTransmission(TMP117);
  Wire.write(0x00);
  if (Wire.endTransmission(false)) return false;
  if (Wire.requestFrom(TMP117, (uint8_t)2) != 2) return false;
  const uint8_t msb = Wire.read();
  const uint8_t lsb = Wire.read();
  const int16_t raw = (int16_t)((msb << 8) | lsb);
  c_ = raw * 0.0078125f;
  rh_ = NAN;
  return true;
}
