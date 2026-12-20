#include "display_st7796.h"
#include <Arduino.h>
#include <SPI.h>
#include "config.h"

namespace st7796 {
namespace {
SPIClass spi(VSPI);
const SPISettings SET(40000000, MSBFIRST, SPI_MODE0);

void cmd(uint8_t c) { digitalWrite(PIN_LCD_DC, LOW); spi.transfer(c); digitalWrite(PIN_LCD_DC, HIGH); }
void cmdData(uint8_t c, const uint8_t* d, size_t n) {
  spi.beginTransaction(SET); digitalWrite(PIN_LCD_CS, LOW);
  cmd(c); if (n) spi.writeBytes(d, n);
  digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction();
}
void cmd1(uint8_t c, uint8_t v) { cmdData(c, &v, 1); }
void window(int x1, int y1, int x2, int y2) {
  uint8_t c[4] = {(uint8_t)(x1 >> 8), (uint8_t)x1, (uint8_t)(x2 >> 8), (uint8_t)x2};
  uint8_t r[4] = {(uint8_t)(y1 >> 8), (uint8_t)y1, (uint8_t)(y2 >> 8), (uint8_t)y2};
  cmdData(0x2A, c, 4); cmdData(0x2B, r, 4);
}
}  // namespace

bool begin() {
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_LCD_DC, OUTPUT); pinMode(PIN_LCD_RST, OUTPUT);
  ledcAttach(PIN_LCD_BL, 5000, 8); ledcWrite(PIN_LCD_BL, 0);
  spi.begin(PIN_LCD_SCLK, PIN_LCD_MISO, PIN_LCD_MOSI, PIN_LCD_CS);
  digitalWrite(PIN_LCD_RST, HIGH); delay(10); digitalWrite(PIN_LCD_RST, LOW); delay(20); digitalWrite(PIN_LCD_RST, HIGH); delay(120);
  cmdData(0x01, nullptr, 0); delay(150);                 // Software-Reset
  cmdData(0x11, nullptr, 0); delay(120);                 // Sleep out
  cmd1(0xF0, 0xC3); cmd1(0xF0, 0x96);                    // Befehlssatz freischalten
  cmd1(0x36, 0x48);                                      // Hochformat, BGR
  cmd1(0x3A, 0x55);                                      // RGB565
  cmd1(0xB4, 0x01);
  { const uint8_t d[] = {0x80, 0x02, 0x3B}; cmdData(0xB6, d, sizeof d); }
  { const uint8_t d[] = {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33}; cmdData(0xE8, d, sizeof d); }
  cmd1(0xC1, 0x06); cmd1(0xC2, 0xA7); cmd1(0xC5, 0x18); delay(120);
  { const uint8_t d[] = {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B}; cmdData(0xE0, d, sizeof d); }
  { const uint8_t d[] = {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B}; cmdData(0xE1, d, sizeof d); }
  delay(120);
  cmd1(0xF0, 0x3C); cmd1(0xF0, 0x69); delay(120);       // Befehlssatz sperren
  cmdData(0x21, nullptr, 0);                             // Inversion an (IPS)
  cmdData(0x29, nullptr, 0); delay(20);                  // Display an
  return true;
}

void write(int x1, int y1, int x2, int y2, const uint16_t* px) {
  window(x1, y1, x2, y2);
  spi.beginTransaction(SET); digitalWrite(PIN_LCD_CS, LOW);
  cmd(0x2C);
  spi.writeBytes((const uint8_t*)px, (size_t)(x2 - x1 + 1) * (y2 - y1 + 1) * 2);
  digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction();
}

void setBacklight(uint8_t percent) { ledcWrite(PIN_LCD_BL, (uint32_t)percent * 255 / 100); }
}  // namespace st7796
