#pragma once
#include <math.h>
#include <stdint.h>
#include "telegram.h"

// Ist-/Soll-Werte aus den Busdaten in wahrer Rahmung (docs/de/protokoll.md; teils Hypothese).
// Rein, ohne Arduino: die Zeit kommt als Parameter. Die JSON-Ausgabe liegt im Web-Adapter.
struct Val {
  float v = NAN;
  uint32_t ms = 0;   // Zeitpunkt der letzten Aktualisierung
  bool valid() const { return !isnan(v); }
};

struct PlantValues {
  Val tIst, hIst, tSoll, hSoll;   // Soll: aus gesehenem Befehl (28: 0,1 °C, 52: %) oder aus der Antwort auf die Abfrage 29 (ganze °C) bzw. 53 (%) (protocol.md 37)
  Val dauerSoll;     // Dauer in Minuten aus dem Befehl 1E (16 Bit LE, Sekunden); 0 = Aus
  Val restMin;       // Restdauer in Minuten aus der Antwort auf 65 (Bytes 1-2, Sekunden); 0 = abgelaufen/aus
  Val nachlaufMin;   // Nachlauf-Restdauer in Minuten aus der Antwort auf 25 (Bytes 5-6, Sekunden); 0 = kein Nachlauf
  Val wasserByte;    // Antwort auf 64, Byte 3: 0x20 = Wasser leer (Hypothese, Mitschnitte wl_06/wl_07)
  Val heizByte;      // Antwort auf 64, Byte 2: Bit 0x04 = Ofen heizt, 0x08 = Verdampfer heizt (aktiv-high)
  Val ofenSoll, verdSoll;   // Antwort auf 23 / 51 (Abfragen des Bedienteils im Leerlauf): Ofen / Verdampfer im Programm an (1) oder aus (0) (protocol.md 37)
  Val statusByte;    // Antwort auf 64, Byte 1 (Schaltbyte), aktiv-high: 0x01 Licht, 0x04 Lüfter, 0x10 Ofen, 0x20 Verdampfer, 0x40 Soll-Feuchte > 0 bei laufendem Programm (protocol.md 43), 0x80 Nachlauf
};

// Codes (erstes Nutzdatenbyte, wahre Bytes; Zuordnung docs/de/protokoll.md)
namespace code {
constexpr uint8_t ANMELDUNG = 0x5C, ANMELDUNG2 = 0x9B;
constexpr uint8_t Q_STATUS = 0x64, Q_IST = 0x65, Q_NACHLAUF = 0x25, Q_B7 = 0xB7;   // Abfragen
// Soll-Abfragen (protocol.md 37): Abfragecode = Setzcode + 1, Antwort = 1 Datenbyte mit dem eingestellten Wert
constexpr uint8_t Q_OFEN = 0x23, Q_VERD = 0x51, Q_SOLL_T = 0x29, Q_SOLL_H = 0x53, Q_51 = Q_VERD;
constexpr uint8_t NACHLAUF_AUS = 0x8C;   // ohne Daten wie eine Abfrage, beendet den Nachlauf (Bedienteil und eigener Sender, protocol.md 35)
constexpr uint8_t TEMP = 0x28, DAUER = 0x1E, FEUCHTE = 0x52;                                                  // Sollwerte
constexpr uint8_t OFEN = 0x22, VERDAMPFER = 0x50, LUEFTER = 0x32, LICHT = 0x3C;                              // an/aus: 01/00
constexpr uint8_t NACHLAUFZEIT = 0x24;   // 00 00 00 00 lo hi: Nachlaufzeit in s für das Programmende, 0 = kein Nachlauf (protocol.md 41); Abfrage 25
constexpr uint8_t ZUSATZ_96 = 0x96;      // nach Ofen ein (Sinn offen)
}

// Schaltbyte (Byte 1 der Antwort auf 64), wahre Bytes (protocol.md 33-35). 0x80 = Nachlauf (Lüfter läuft nach, 0x10 dabei = Trocknungsheizung),
// Ofen = 0x10 ohne Nachlauf. 0x08 Bedeutung offen (in 98/88/58).
inline bool statusNachlauf(uint8_t x) { return x & 0x80; }
inline bool statusOfen(uint8_t x) { return (x & 0x10) && !(x & 0x80); }
inline bool statusVerdampfer(uint8_t x) { return x & 0x20; }
inline bool statusLuefter(uint8_t x) { return x & 0x04; }
inline bool statusLicht(uint8_t x) { return x & 0x01; }
// Heizbits (Byte 2): Zweipunktregelung der Leistungseinheit, Zyklus ca. 60 s.
inline bool heiztOfen(uint8_t x1) { return x1 & 0x04; }
inline bool heiztVerdampfer(uint8_t x1) { return x1 & 0x08; }
inline bool wasserLeerB3(uint8_t b3) { return (b3 & 0x20) != 0; }   // 64, Byte 3: 0x20 = Wasserbehälter leer (Alarm bis Verdampfer aus, protocol.md 37)

// Erkannter Befehl des Bedienteils (alles außer Abfragen) im Klartext, z. B. "Lüfter an (32 01)". Rückgabe: Länge, 0 = kein Befehl.
size_t describeCommand(const Telegram& t, char* out, size_t n);
// Antwort der Leistungseinheit auf 64 (Schaltzustand), 65 (Ist-Werte) und 25 (Nachlauf) im Klartext. Rückgabe: Länge, 0 = keine auswertbare Antwort.
size_t describeResponse(const Telegram& t, char* out, size_t n);

class ValueDecoder {
 public:
  void update(const Telegram& t, uint32_t nowMs);
  const PlantValues& values() const { return v_; }
 private:
  PlantValues v_;
};
