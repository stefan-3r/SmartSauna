#include "values.h"
#include <stdio.h>
#include <string.h>

static void put(Val& x, float v, uint32_t nowMs) { x.v = v; x.ms = nowMs; }

static int nutz(const Half& h) { return h.len > 2 ? h.data[2] - 0x41 : 0; }   // Anzahl Code + Daten (aus dem Längenbyte)
static uint16_t le16(const Half& h, int i) { return (uint16_t)(h.data[i] | (h.data[i + 1] << 8)); }

// Antwort der Leistungseinheit (b) auf Code c mit mindestens k Datenbytes nach dem Code, CRC ok
static bool antwort(const Telegram& t, uint8_t c, int k) { return t.crc_b == 1 && t.b.code() == c && nutz(t.b) >= 1 + k; }

// Sollwert-Befehl: aus a (Bedienteil), sonst aus dem Echo der Leistungseinheit; nur mit gültiger CRC
static const Half* befehl(const Telegram& t) {
  if (t.crc_a == 1) return &t.a;
  if (t.crc_b == 1) return &t.b;
  return nullptr;
}

void ValueDecoder::update(const Telegram& t, uint32_t nowMs) {
  const Half& b = t.b;
  const int d = DATA + 1;   // erstes Datenbyte nach dem Code
  if (antwort(t, code::Q_STATUS, 3)) {   // 64: Schaltbyte, Heizbits, Wasser, ... (6 Bytes)
    put(v_.statusByte, b.data[d], nowMs);
    put(v_.heizByte, b.data[d + 1], nowMs);
    put(v_.wasserByte, b.data[d + 2], nowMs);
  }
  if (antwort(t, code::Q_IST, 6)) {      // 65: Restdauer (s, LE), 00 00, Ist-Temperatur °C, Ist-Feuchte %
    put(v_.restMin, le16(b, d) / 60.0f, nowMs);
    put(v_.tIst, b.data[d + 4], nowMs);
    put(v_.hIst, b.data[d + 5], nowMs);
  }
  if (antwort(t, code::Q_NACHLAUF, 6) && !b.data[d] && !b.data[d + 1] && !b.data[d + 2] && !b.data[d + 3])
    put(v_.nachlaufMin, le16(b, d + 4) / 60.0f, nowMs);   // 25: 00 00 00 00, Nachlauf (s, LE)
  if (antwort(t, code::Q_SOLL_T, 1)) put(v_.tSoll, b.data[d], nowMs);      // 29: Soll-Temperatur in ganzen °C
  if (antwort(t, code::Q_SOLL_H, 1)) put(v_.hSoll, b.data[d], nowMs);      // 53: Soll-Feuchte in %
  if (antwort(t, code::Q_OFEN, 1)) put(v_.ofenSoll, b.data[d], nowMs);     // 23: Ofen 1/0
  if (antwort(t, code::Q_VERD, 1)) put(v_.verdSoll, b.data[d], nowMs);     // 51: Verdampfer 1/0
  const Half* h = befehl(t);
  if (!h || h->len <= DATA) return;
  uint8_t c = h->data[DATA];
  int m = nutz(*h);
  if (c == code::TEMP && m == 3) put(v_.tSoll, le16(*h, d) / 10.0f, nowMs);   // 0,1 °C
  if (c == code::DAUER && m == 3) {                                             // Sekunden, 0 = Aus
    float min = le16(*h, d) / 60.0f;
    put(v_.dauerSoll, min, nowMs);
    put(v_.restMin, min, nowMs);   // frisch gestellt: Restdauer = Soll
  }
  if (c == code::FEUCHTE && m == 2) put(v_.hSoll, h->data[d], nowMs);           // %
}

static const char* anAus(uint8_t v) { return v == 1 ? "an" : v == 0 ? "aus" : "?"; }

size_t describeCommand(const Telegram& t, char* out, size_t n) {
  if (!n) return 0;
  out[0] = 0;
  const Half& a = t.a;
  int m = nutz(a);
  if (t.crc_a != 1 || m < 1) return 0;
  if (m == 1 && a.data[DATA] == code::NACHLAUF_AUS) return (size_t)snprintf(out, n, "Nachlauf beenden (8C)") < n ? strlen(out) : n - 1;
  if (m < 2) return 0;   // Abfrage (nur Code)
  uint8_t c = a.data[DATA], v = a.data[DATA + 1];
  uint16_t w = m >= 3 ? le16(a, DATA + 1) : 0;
  char what[48] = "";
  switch (c) {
    case code::ANMELDUNG: snprintf(what, sizeof what, "Anmeldung"); break;
    case code::ANMELDUNG2: snprintf(what, sizeof what, "Anmeldung (2)"); break;
    case code::LUEFTER: snprintf(what, sizeof what, "Lüfter %s", anAus(v)); break;
    case code::VERDAMPFER: snprintf(what, sizeof what, "Verdampfer %s", anAus(v)); break;
    case code::OFEN: snprintf(what, sizeof what, "Ofen %s", v == 1 ? "ein" : v == 0 ? "aus" : "?"); break;
    case code::LICHT: snprintf(what, sizeof what, "Licht %s (Polarität offen)", anAus(v)); break;
    case code::FEUCHTE: snprintf(what, sizeof what, "Soll-Feuchte %d %%", v); break;
    case code::TEMP: if (m == 3) snprintf(what, sizeof what, "Soll-Temperatur %.1f °C", w / 10.0f); break;
    case code::DAUER: if (m == 3) { if (w) snprintf(what, sizeof what, "Dauer %d:%02d h", w / 3600, (w / 60) % 60); else snprintf(what, sizeof what, "Aus (Dauer 0)"); } break;
    case code::NACHLAUFZEIT: if (m == 7) { uint16_t s = le16(a, DATA + 5); if (s) snprintf(what, sizeof what, "Nachlaufzeit %d:%02d", s / 60, s % 60); else snprintf(what, sizeof what, "Nachlaufzeit 0 (kein Nachlauf)"); } break;
    case code::ZUSATZ_96: snprintf(what, sizeof what, "Zusatzbefehl %02X (Bedeutung offen)", c); break;
  }
  if (!what[0]) snprintf(what, sizeof what, "unbekannter Befehl");
  int k = snprintf(out, n, "%s (", what);
  for (int i = DATA; i < DATA + m && k > 0 && (size_t)k < n; i++) k += snprintf(out + k, n - k, "%s%02X", i > DATA ? " " : "", a.data[i]);
  if (k > 0 && (size_t)k < n) k += snprintf(out + k, n - k, ")");
  return k > 0 ? (size_t)(k < (int)n ? k : n - 1) : 0;
}

size_t describeResponse(const Telegram& t, char* out, size_t n) {
  if (!n) return 0;
  out[0] = 0;
  const Half& b = t.b;
  const int d = DATA + 1;
  int w = 0;
  if (antwort(t, code::Q_STATUS, 3)) {
    uint8_t x = b.data[d], x1 = b.data[d + 1];
    w = snprintf(out, n, "Ofen %s%s, Verdampfer %s%s, Lüfter %s, Licht %s%s%s (Schaltbyte %02X, Heizbits %02X, Byte3 %02X)",
                 statusOfen(x) ? "an" : "aus", statusOfen(x) && heiztOfen(x1) ? " heizt" : "", statusVerdampfer(x) ? "an" : "aus",
                 statusVerdampfer(x) && heiztVerdampfer(x1) ? " heizt" : "", statusLuefter(x) ? "an" : "aus", statusLicht(x) ? "an" : "aus",
                 statusNachlauf(x) ? ", Nachlauf" : "", wasserLeerB3(b.data[d + 2]) ? ", WASSER LEER?" : "", x, x1, b.data[d + 2]);
  } else if (antwort(t, code::Q_IST, 6)) {
    uint16_t r = le16(b, d);
    w = snprintf(out, n, "Ist-Temperatur %d °C, Ist-Feuchte %d %%, Restdauer %d:%02d", b.data[d + 4], b.data[d + 5], r / 3600, (r / 60) % 60);
  } else if (antwort(t, code::Q_NACHLAUF, 6)) {
    uint16_t r = le16(b, d + 4);
    w = r ? snprintf(out, n, "Nachlauf noch %d:%02d", r / 60, r % 60) : snprintf(out, n, "kein Nachlauf");
  } else if (antwort(t, code::Q_SOLL_T, 1)) {
    w = snprintf(out, n, "Soll-Temperatur %d °C (Abfrage 29)", b.data[d]);
  } else if (antwort(t, code::Q_SOLL_H, 1)) {
    w = snprintf(out, n, "Soll-Feuchte %d %% (Abfrage 53)", b.data[d]);
  } else if (antwort(t, code::Q_OFEN, 1)) {
    w = snprintf(out, n, "Ofen im Programm %s (Abfrage 23)", anAus(b.data[d]));
  } else if (antwort(t, code::Q_VERD, 1)) {
    w = snprintf(out, n, "Verdampfer im Programm %s (Abfrage 51)", anAus(b.data[d]));
  }
  return w > 0 ? (size_t)(w < (int)n ? w : n - 1) : 0;
}
