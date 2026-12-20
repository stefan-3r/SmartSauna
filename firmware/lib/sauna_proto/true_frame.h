#pragma once
#include <stddef.h>
#include <stdint.h>

// Rahmung des Griffin-Busses (docs/de/protokoll.md): UART 8N1, LSB zuerst, NICHT invertiert (Ruhe = A>B),
// Prüfsumme CRC-16/XMODEM (Poly 0x1021, Init 0, ohne Spiegelung, XorOut 0) über alle Bytes ab dem zweiten, hi vor lo.
//   Bedienteil:       54 51 L 09 07 51 <Code> <Daten> CRChi CRClo     L = 0x41 + Anzahl Bytes (Code + Daten)
//   Leistungseinheit: CC CC CC CC F0 54 52 L 07 0A 51 <Code> <Daten> CRChi CRClo   (Vorspann CC CC CC CC F0, dann gleicher Aufbau)
namespace tf {

constexpr size_t HEAD = 6;         // 54 5x L 0x 0x 51
constexpr uint8_t BT = 0x51, LE = 0x52;   // zweites Byte: Absender

uint16_t crcXmodem(const uint8_t* d, size_t n);
// Bedienteil-Telegramm aus Nutzdaten (Code + Daten) bauen; Rückgabe Länge (m + 8) oder 0, wenn cap zu klein oder m = 0.
size_t build(const uint8_t* payload, size_t m, uint8_t* out, size_t cap);
// CRC eines Rahmens prüfen (ab 54, ohne Vorspann).
bool check(const uint8_t* d, size_t n);
// Erwartete Rahmenlänge (ab 54) aus dem Längenbyte, 0 = kein gültiger Kopf (54 51|52 L mit 0x42 <= L <= 0x7F).
size_t frameLen(const uint8_t* d, size_t n);

}  // namespace tf
