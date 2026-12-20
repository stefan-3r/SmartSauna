// Native Tests (pio test -e native) für lib/sauna_proto in wahrer Rahmung (docs/de/protokoll.md): Rahmen bauen/prüfen, Bytelauf zerlegen,
// Werte dekodieren, Klartext, TxGate. Alle Rahmen stammen bitgenau aus Mitschnitten des Busses (Datei je Test angegeben).
#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include "telegram.h"
#include "values.h"
#include "tx_gate.h"
#include "true_frame.h"

static size_t hexBytes(const char* s, uint8_t* out, size_t cap) {
  size_t n = 0; unsigned v; int k;
  while (n < cap && sscanf(s, " %2x%n", &v, &k) == 1) { out[n++] = (uint8_t)v; s += k; }
  return n;
}
static Telegram run(const char* s) {   // ein Bytelauf, wie ihn der UART zwischen zwei Pausen liest
  uint8_t d[128]; size_t n = hexBytes(s, d, sizeof d);
  Telegram t; parseRun(d, nullptr, n, t);
  return t;
}

// --- Rahmen bauen (Mitschnitte 14, 32a: Griffin; 30: ESP, von der LE beantwortet) ---
static void expectTel(std::initializer_list<uint8_t> payload, std::initializer_list<uint8_t> want) {
  uint8_t p[16], out[32]; size_t m = 0;
  for (uint8_t b : payload) p[m++] = b;
  size_t n = tf::build(p, m, out, sizeof out);
  TEST_ASSERT_EQUAL_UINT(want.size(), n);
  size_t i = 0;
  for (uint8_t b : want) TEST_ASSERT_EQUAL_HEX8(b, out[i++]);
  TEST_ASSERT_TRUE(tf::check(out, n));
  TEST_ASSERT_EQUAL_UINT(n, tf::frameLen(out, n));
}
void test_rahmen_griffin() {
  expectTel({0x5C, 0x01}, {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x5C, 0x01, 0x3D, 0x5A});   // Anmeldung
  expectTel({0x9B, 0x03}, {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x9B, 0x03, 0x92, 0xDB});   // Anmeldung 2
  expectTel({0x64}, {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0x64, 0x07, 0x94});               // Abfrage Schaltzustand
  expectTel({0x65}, {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0x65, 0x17, 0xB5});               // Abfrage Ist-Werte
  expectTel({0x25}, {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0x25, 0x5F, 0x71});               // Abfrage Nachlauf
  expectTel({0xB7}, {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0xB7, 0xFC, 0x8A});
  expectTel({0x32, 0x01}, {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x32, 0x01, 0x15, 0x7F});   // Lüfter an
  expectTel({0x32, 0x00}, {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x32, 0x00, 0x05, 0x5E});   // Lüfter aus
  expectTel({0x22, 0x00}, {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x22, 0x00, 0x06, 0x2D});   // Ofen aus (wl_09)
  expectTel({0x28, 0x58, 0x02}, {0x54, 0x51, 0x44, 0x09, 0x07, 0x51, 0x28, 0x58, 0x02, 0x34, 0x17});   // Soll 60,0 °C (lang_00)
  expectTel({0x1E, 0x00, 0x00}, {0x54, 0x51, 0x44, 0x09, 0x07, 0x51, 0x1E, 0x00, 0x00, 0xE4, 0x46});   // Dauer 0 = Aus
  expectTel({0x24, 0x00, 0x00, 0x00, 0x00, 0x8C, 0x0A}, {0x54, 0x51, 0x48, 0x09, 0x07, 0x51, 0x24, 0x00, 0x00, 0x00, 0x00, 0x8C, 0x0A, 0x47, 0xA3});
  expectTel({0x96, 0x00, 0x00, 0x01}, {0x54, 0x51, 0x45, 0x09, 0x07, 0x51, 0x96, 0x00, 0x00, 0x01, 0xF4, 0xA3});
}
void test_rahmen_le_crc_und_laenge() {
  const uint8_t a[] = {0x54, 0x52, 0x48, 0x07, 0x0A, 0x51, 0x65, 0x00, 0x00, 0x00, 0x00, 0x13, 0x23, 0xFD, 0xE8};   // 32a
  TEST_ASSERT_TRUE(tf::check(a, sizeof a));
  TEST_ASSERT_EQUAL_UINT(sizeof a, tf::frameLen(a, sizeof a));
  uint8_t b[sizeof a]; memcpy(b, a, sizeof a); b[11] ^= 1;
  TEST_ASSERT_FALSE(tf::check(b, sizeof b));
  const uint8_t kein[] = {0xCC, 0xCC, 0xCC};
  TEST_ASSERT_EQUAL_UINT(0, tf::frameLen(kein, sizeof kein));
}

// --- Bytelauf zerlegen ---
void test_lauf_griffin_mit_antwort() {   // lang_01_ein 0,099 s
  Telegram t = run("54 51 42 09 07 51 64 07 94 CC CC CC CC F0 54 52 48 07 0A 51 64 10 B6 00 00 05 FF 1F 92");
  TEST_ASSERT_EQUAL(9, t.a.len);
  TEST_ASSERT_EQUAL(15, t.b.len);
  TEST_ASSERT_EQUAL_HEX8(0x54, t.b.data[0]);   // Vorspann CC CC CC CC F0 gehört nicht zum Rahmen
  TEST_ASSERT_EQUAL(1, t.crc_a);
  TEST_ASSERT_EQUAL(1, t.crc_b);
  TEST_ASSERT_EQUAL_HEX(0x64, t.code);
  TEST_ASSERT_EQUAL(5, t.junk);
}
void test_lauf_nur_antwort_und_muell() {   // eigene Sendung schon abgeschnitten, Müllbyte 00 der Treiber-Abschaltung davor
  Telegram t = run("00 CC CC CC CC F0 54 52 43 07 0A 51 5C 01 13 F6");
  TEST_ASSERT_EQUAL(0, t.a.len);
  TEST_ASSERT_EQUAL(-1, t.crc_a);
  TEST_ASSERT_EQUAL(1, t.crc_b);
  TEST_ASSERT_EQUAL_HEX(0x5C, t.code);
  TEST_ASSERT_EQUAL(6, t.junk);
}
void test_lauf_abgeschnitten_und_verfaelscht() {
  Telegram t = run("54 51 42 09 07 51 25 5F 71 CC CC CC CC F0 54 52 48 07 0A 51 25 00 00");
  TEST_ASSERT_EQUAL(1, t.crc_a);
  TEST_ASSERT_EQUAL(0, t.crc_b);   // unvollständig
  t = run("54 51 42 09 07 51 25 5F 70");
  TEST_ASSERT_EQUAL(0, t.crc_a);
  t = run("00 00 FF");
  TEST_ASSERT_EQUAL(0, t.a.len); TEST_ASSERT_EQUAL(0, t.b.len); TEST_ASSERT_EQUAL(-1, t.code); TEST_ASSERT_EQUAL(3, t.junk);
}

// --- Werte (Bitbelegung aus den Griffin-Mitschnitten, protocol.md 33) ---
void test_werte_ofen_an_ist_und_restdauer() {   // lang_01_ein: Ofen eingeschaltet, 10 min Dauer
  ValueDecoder d;
  d.update(run("54 51 42 09 07 51 64 07 94 CC CC CC CC F0 54 52 48 07 0A 51 64 10 B6 00 00 05 FF 1F 92"), 1);
  d.update(run("54 51 42 09 07 51 65 17 B5 CC CC CC CC F0 54 52 48 07 0A 51 65 58 02 00 00 14 25 3D EC"), 2);
  const PlantValues& v = d.values();
  uint8_t x = (uint8_t)v.statusByte.v, x1 = (uint8_t)v.heizByte.v;
  TEST_ASSERT_TRUE(statusOfen(x)); TEST_ASSERT_FALSE(statusVerdampfer(x)); TEST_ASSERT_FALSE(statusLuefter(x)); TEST_ASSERT_FALSE(statusNachlauf(x));
  TEST_ASSERT_TRUE(heiztOfen(x1));
  TEST_ASSERT_FALSE(wasserLeerB3((uint8_t)v.wasserByte.v));
  TEST_ASSERT_EQUAL_FLOAT(10.0f, v.restMin.v);   // 0x0258 = 600 s
  TEST_ASSERT_EQUAL_FLOAT(20.0f, v.tIst.v);
  TEST_ASSERT_EQUAL_FLOAT(37.0f, v.hIst.v);
}
void test_werte_verdampfer_licht_wasser_leer() {   // wl_06_nachfuellen: Ofen + Verdampfer + Licht, Wasseralarm
  ValueDecoder d;
  d.update(run("54 51 42 09 07 51 64 07 94 CC CC CC CC F0 54 52 48 07 0A 51 64 31 B6 20 01 00 6E 03 29"), 1);
  uint8_t x = (uint8_t)d.values().statusByte.v;
  TEST_ASSERT_TRUE(statusOfen(x)); TEST_ASSERT_TRUE(statusVerdampfer(x)); TEST_ASSERT_TRUE(statusLicht(x));
  TEST_ASSERT_TRUE(wasserLeerB3((uint8_t)d.values().wasserByte.v));
  d.update(run("54 51 42 09 07 51 65 17 B5 CC CC CC CC F0 54 52 48 07 0A 51 65 B9 04 00 00 31 31 95 57"), 2);
  TEST_ASSERT_EQUAL_FLOAT(49.0f, d.values().tIst.v);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0x04B9 / 60.0f, d.values().restMin.v);
}
void test_soll_abfragen_23_51_29_53() {   // bf_dauerende 3,9-5,5 s (Bedienteil im Leerlauf fragt die Sollwerte; docs/de/protokoll.md): Ofen aus, Verdampfer an, 50 °C, 20 %
  ValueDecoder d;
  d.update(run("54 51 42 09 07 51 23 3F B7 CC CC CC CC F0 54 52 43 07 0A 51 23 00 1B B0"), 1);
  d.update(run("54 51 42 09 07 51 51 61 62 CC CC CC CC F0 54 52 43 07 0A 51 51 01 65 AA"), 2);
  d.update(run("54 51 42 09 07 51 29 9E FD CC CC CC CC F0 54 52 43 07 0A 51 29 32 E2 6A"), 3);
  d.update(run("54 51 42 09 07 51 53 41 20 CC CC CC CC F0 54 52 43 07 0A 51 53 14 41 5C"), 4);
  const PlantValues& v = d.values();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, v.ofenSoll.v);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, v.verdSoll.v);
  TEST_ASSERT_EQUAL_FLOAT(50.0f, v.tSoll.v);   // ganze °C
  TEST_ASSERT_EQUAL_FLOAT(20.0f, v.hSoll.v);
  char o[96];
  TEST_ASSERT_TRUE(describeResponse(run("54 51 42 09 07 51 29 9E FD CC CC CC CC F0 54 52 43 07 0A 51 29 32 E2 6A"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "50 °C"));
  d.update(run("54 51 42 09 07 51 51 61 62 CC CC CC CC F0 54 52 43 07 0A 51 51 00 75 8B"), 5);   // lang_01_ein: nur Ofen, Verdampfer 0
  TEST_ASSERT_EQUAL_FLOAT(0.0f, d.values().verdSoll.v);
  d.update(run("54 51 42 09 07 51 29 9E FD CC CC CC CC F0 54 52 43 07 0A 51 29 32 E2 6B"), 6);   // CRC falsch: nicht übernehmen
  TEST_ASSERT_EQUAL_FLOAT(50.0f, d.values().tSoll.v);
}
void test_werte_aus_und_nachlauf() {   // wl_09_aus: Ofen aus, Dauer 0, Nachlauf 45 min
  ValueDecoder d;
  d.update(run("54 51 43 09 07 51 22 00 06 2D CC CC CC CC F0 54 52 43 07 0A 51 22 00 28 81"), 1);
  d.update(run("54 51 44 09 07 51 1E 00 00 E4 46 CC CC CC CC F0 54 52 44 07 0A 51 1E 00 00 8D EA"), 2);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, d.values().dauerSoll.v);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, d.values().restMin.v);
  d.update(run("54 51 42 09 07 51 25 5F 71 CC CC CC CC F0 54 52 48 07 0A 51 25 00 00 00 00 8C 0A 9D 9A"), 3);
  TEST_ASSERT_EQUAL_FLOAT(45.0f, d.values().nachlaufMin.v);   // 0x0A8C = 2700 s
  d.update(run("54 51 42 09 07 51 64 07 94 CC CC CC CC F0 54 52 48 07 0A 51 64 99 1E 00 00 02 48 E5 B2"), 4);
  uint8_t x = (uint8_t)d.values().statusByte.v;
  TEST_ASSERT_TRUE(statusNachlauf(x)); TEST_ASSERT_FALSE(statusOfen(x));
  // eigener Sender: 98 Nachlauf mit Trocknungsheizung, 88 nur Lüften, 58 Ofen ein (Dauer gesetzt, kein Nachlauf), 8C -> 00
  TEST_ASSERT_TRUE(statusNachlauf(0x98)); TEST_ASSERT_TRUE(statusNachlauf(0x88)); TEST_ASSERT_FALSE(statusOfen(0x98));
  TEST_ASSERT_TRUE(statusOfen(0x58)); TEST_ASSERT_FALSE(statusNachlauf(0x58)); TEST_ASSERT_TRUE(statusOfen(0x10)); TEST_ASSERT_FALSE(statusNachlauf(0x00));
}
void test_werte_sollwerte() {   // lang_00 (60 °C, 10 min), 32a (90 °C, 4:00 h), Soll-Feuchte nur als Echo der LE (lang_00)
  ValueDecoder d;
  d.update(run("54 51 44 09 07 51 28 58 02 34 17 CC CC CC CC F0 54 52 44 07 0A 51 28 58 02 5D BB"), 1);
  TEST_ASSERT_EQUAL_FLOAT(60.0f, d.values().tSoll.v);
  d.update(run("54 51 44 09 07 51 28 84 03 74 7C CC CC CC CC F0 54 52 44 07 0A 51 28 84 03 1D D0"), 2);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, d.values().tSoll.v);
  d.update(run("54 51 44 09 07 51 1E 40 38 5E D1 CC CC CC CC F0 54 52 44 07 0A 51 1E 40 38 37 7D"), 3);
  TEST_ASSERT_EQUAL_FLOAT(240.0f, d.values().dauerSoll.v);
  TEST_ASSERT_EQUAL_FLOAT(240.0f, d.values().restMin.v);
  d.update(run("CC CC CC CC F0 54 52 43 07 0A 51 52 46 08 DA"), 4);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, d.values().hSoll.v);
}
void test_werte_nur_mit_gueltiger_crc() {
  ValueDecoder d;
  d.update(run("54 51 42 09 07 51 65 17 B5 CC CC CC CC F0 54 52 48 07 0A 51 65 58 02 00 00 14 25 3D ED"), 1);   // CRC falsch
  TEST_ASSERT_FALSE(d.values().tIst.valid());
  d.update(run("54 51 44 09 07 51 28 58 02 34 18"), 2);
  TEST_ASSERT_FALSE(d.values().tSoll.valid());
  d.update(run("54 51 42 09 07 51 64 07 94"), 3);   // Abfrage ohne Antwort
  TEST_ASSERT_FALSE(d.values().statusByte.valid());
}

// --- Klartext ---
void test_klartext() {
  char o[160];
  TEST_ASSERT_TRUE(describeCommand(run("54 51 43 09 07 51 32 01 15 7F"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "Lüfter an"));
  TEST_ASSERT_TRUE(describeCommand(run("54 51 44 09 07 51 28 84 03 74 7C"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "90.0"));
  TEST_ASSERT_TRUE(describeCommand(run("54 51 44 09 07 51 1E 40 38 5E D1"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "4:00"));
  TEST_ASSERT_TRUE(describeCommand(run("54 51 43 09 07 51 5C 01 3D 5A"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "Anmeldung"));
  TEST_ASSERT_EQUAL(0, describeCommand(run("54 51 42 09 07 51 64 07 94"), o, sizeof o));   // Abfrage ist kein Befehl
  TEST_ASSERT_TRUE(describeCommand(run("54 51 42 09 07 51 8C 7B B2"), o, sizeof o) > 0);   // 8C: Nachlauf beenden
  TEST_ASSERT_NOT_NULL(strstr(o, "Nachlauf beenden"));
  char klein[8];
  TEST_ASSERT_TRUE(describeCommand(run("54 51 43 09 07 51 32 01 15 7F"), klein, sizeof klein) < sizeof klein);
  TEST_ASSERT_TRUE(describeResponse(run("54 51 42 09 07 51 64 07 94 CC CC CC CC F0 54 52 48 07 0A 51 64 31 B6 20 01 00 6E 03 29"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "Verdampfer an"));
  TEST_ASSERT_NOT_NULL(strstr(o, "WASSER"));
  TEST_ASSERT_TRUE(describeResponse(run("54 51 42 09 07 51 65 17 B5 CC CC CC CC F0 54 52 48 07 0A 51 65 58 02 00 00 14 25 3D EC"), o, sizeof o) > 0);
  TEST_ASSERT_NOT_NULL(strstr(o, "Ist-Temperatur 20"));
  TEST_ASSERT_NOT_NULL(strstr(o, "0:10"));
}

// --- TxGate: einziger Weg zum Bus, Standard gesperrt ---
class FakePort : public IBusPort {
 public:
  int writes = 0;
  void begin() override {}
  bool poll(Telegram&) override { return false; }
  uint32_t frameErrors() const override { return 0; }
  uint32_t baud() const override { return 0; }
  void setBaud(uint32_t) override {}
  void setInvert(bool) override {}
 private:
  bool write(const uint8_t*, size_t) override { writes++; return true; }
};

void test_txgate_standard_gesperrt() {
  FakePort p;
  TxGate g;
  const uint8_t d[] = {1, 2, 3};
  TEST_ASSERT_FALSE(g.unlocked());
  TxResult r = g.send(p, d, 3);
  TEST_ASSERT_TRUE(r == (TxGate::buildAllowed ? TxResult::GESPERRT_LAUFZEIT : TxResult::GESPERRT_BUILD));
  TEST_ASSERT_EQUAL(0, p.writes);
}

void test_txgate_build_flag_sperrt_trotz_freigabe() {
  if (TxGate::buildAllowed) TEST_IGNORE_MESSAGE("Build mit SAUNA_TX_BUILD_ALLOWED=1");
  FakePort p;
  TxGate g;
  g.setBedienteilAbgezogen(true);
  TEST_ASSERT_FALSE(g.unlock());
  TEST_ASSERT_FALSE(g.unlocked());
  const uint8_t d[] = {1};
  TEST_ASSERT_TRUE(g.send(p, d, 1) == TxResult::GESPERRT_BUILD);
  TEST_ASSERT_EQUAL(0, p.writes);
}

void test_txgate_lock_nimmt_ausnahme_zurueck() {
  TxGate g;
  g.setMitBedienteil(true);
  TEST_ASSERT_TRUE(g.mitBedienteil());
  g.lock();
  TEST_ASSERT_FALSE(g.mitBedienteil());
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rahmen_griffin);
  RUN_TEST(test_rahmen_le_crc_und_laenge);
  RUN_TEST(test_lauf_griffin_mit_antwort);
  RUN_TEST(test_lauf_nur_antwort_und_muell);
  RUN_TEST(test_lauf_abgeschnitten_und_verfaelscht);
  RUN_TEST(test_werte_ofen_an_ist_und_restdauer);
  RUN_TEST(test_werte_verdampfer_licht_wasser_leer);
  RUN_TEST(test_soll_abfragen_23_51_29_53);
  RUN_TEST(test_werte_aus_und_nachlauf);
  RUN_TEST(test_werte_sollwerte);
  RUN_TEST(test_werte_nur_mit_gueltiger_crc);
  RUN_TEST(test_klartext);
  RUN_TEST(test_txgate_standard_gesperrt);
  RUN_TEST(test_txgate_build_flag_sperrt_trotz_freigabe);
  RUN_TEST(test_txgate_lock_nimmt_ausnahme_zurueck);
  return UNITY_END();
}
