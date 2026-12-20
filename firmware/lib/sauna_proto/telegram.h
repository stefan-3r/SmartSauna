#pragma once
#include <stdint.h>
#include <stddef.h>

// Ein Telegramm = Rahmen des Bedienteils (a) und Antwort der Leistungseinheit (b), wahre Bytes (docs/de/protokoll.md).
//   a: 54 51 L 09 07 51 <Code> <Daten> CRC CRC     b: 54 52 L 07 0A 51 <Code-Echo> <Daten> CRC CRC (ohne Vorspann CC CC CC CC F0)
// Fehlt eine Seite (z. B. Bedienteil abgezogen, keine Antwort), ist sie leer.
constexpr size_t MAX_HALF = 48;
constexpr size_t DATA = 6;   // Index des Codes in a und b

struct Half {
  uint8_t data[MAX_HALF];
  uint8_t len = 0;
  uint8_t err[MAX_HALF];   // 1 = Stoppbit-/Rahmenfehler, Byte unsicher
  int code() const { return len > DATA ? data[DATA] : -1; }
};

struct Telegram {
  uint32_t id = 0;
  int64_t t_us = 0;
  Half a, b;
  int code = -1;       // Code aus a (sonst aus b), -1 = keiner
  int crc_a = -1;      // -1 = kein Rahmen, 0 = falsch/unvollständig, 1 = ok
  int crc_b = -1;
  bool own = false;    // a ist unsere eigene Sendung (nicht vom Bus gelesen, sondern beim Senden eingetragen)
  uint8_t junk = 0;    // Bytes, die zu keinem Rahmen gehören (z. B. Abschaltflanke des Treibers)
};

// Einen zusammenhängenden Bytelauf (zwischen zwei Pausen) in Rahmen a/b zerlegen. err darf nullptr sein.
// Erkennt Rahmen am Kopf 54 51 bzw. 54 52 und ihrer Länge, Vorspann und Fremdbytes zählen als junk. Setzt code und crc_a/crc_b.
void parseRun(const uint8_t* d, const uint8_t* err, size_t n, Telegram& t);
// code und crc_a/crc_b aus a und b neu bestimmen (nach Änderungen an a/b).
void analyze(Telegram& t);
