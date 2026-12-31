#include "touch_gt911.h"
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "log.h"
#include "haptic_drv2605.h"

namespace gt911 {
namespace {
uint8_t addr = 0x5D;   // INT beim Reset LOW -> 0x5D, HIGH -> 0x14
bool readReg(uint16_t reg, uint8_t* d, size_t n) {
  Wire.beginTransmission(addr); Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return false;
  return Wire.requestFrom((int)addr, (int)n) == (int)n && Wire.readBytes(d, n) == n;
}
void clearStatus() { Wire.beginTransmission(addr); Wire.write(0x81); Wire.write(0x4E); Wire.write(0); Wire.endTransmission(); }
}  // namespace

// I2C-Bus freigeben: ein Teilnehmer, der mitten im Byte stehen blieb, hält SDA auf LOW (Störung, Berührung der Leitungen, ESD).
// Bis zu 9 Takte auf SCL lassen ihn das Byte beenden; danach STOP-Bedingung.
static void busClear() {
  Wire.end();
  pinMode(PIN_TP_SDA, INPUT_PULLUP); pinMode(PIN_TP_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_TP_SCL, HIGH); delayMicroseconds(5);
  for (int i = 0; i < 9 && digitalRead(PIN_TP_SDA) == LOW; i++) {
    digitalWrite(PIN_TP_SCL, LOW); delayMicroseconds(5);
    digitalWrite(PIN_TP_SCL, HIGH); delayMicroseconds(5);
  }
  pinMode(PIN_TP_SDA, OUTPUT_OPEN_DRAIN); digitalWrite(PIN_TP_SDA, LOW); delayMicroseconds(5);   // STOP: SDA steigt bei SCL HIGH
  digitalWrite(PIN_TP_SDA, HIGH); delayMicroseconds(5);
}

bool begin() {
  addr = 0x5D;   // nach dem Reset mit INT LOW gilt wieder die Standardadresse
  busClear();
  pinMode(PIN_TP_INT, OUTPUT); pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_INT, LOW); digitalWrite(PIN_TP_RST, LOW); delay(10);
  digitalWrite(PIN_TP_RST, HIGH); delay(6);                 // Adresse 0x5D wird beim Loslassen des Resets übernommen
  pinMode(PIN_TP_INT, INPUT); delay(50);
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  uint8_t id[4];
  if (!readReg(0x8140, id, 4)) { addr = 0x14; if (!readReg(0x8140, id, 4)) return false; }
  return true;
}

bool read(int& x, int& y) {
  static bool down = false;                                  // Zustand halten: der GT911 meldet nur ca. alle 10 ms neue Daten
  static int lx = 0, ly = 0;
  static uint16_t fehler = 0;
  static uint32_t letzterVersuch = 0;
  uint8_t st;
  bool ok = readReg(0x814E, &st, 1);
  if (ok) fehler = 0;
  else if (++fehler >= 60 && millis() - letzterVersuch >= 3000) {   // ca. 2 s ohne Antwort: Controller und Bus neu starten (Wiederholung höchstens alle 3 s)
    letzterVersuch = millis(); fehler = 0; down = false;
    bool geklappt = begin();
    Con.printf("# touch: GT911 antwortete nicht, neu gestartet (%s)\n", geklappt ? "ok" : "ohne Antwort");
#if HAS_HAPTIC && FEATURE_DISPLAY
    haptic::begin();   // der Bus wurde neu aufgesetzt
#endif
  }
  if (ok && (st & 0x80)) {
    uint8_t n = st & 0x0F;
    down = false;
    if (n > 0) {
      uint8_t p[6];
      if (readReg(0x814F, p, 6)) { lx = p[1] | (p[2] << 8); ly = p[3] | (p[4] << 8); down = true; }
    }
    clearStatus();
  }
  x = lx; y = ly;
  return down;
}
}  // namespace gt911
