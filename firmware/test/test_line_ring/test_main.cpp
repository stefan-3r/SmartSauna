// Native Tests für LineRing (lib/sauna_proto/line_ring.h): Byte-Ring für Logzeilen unterschiedlicher Länge, Basis der DevTools-Console.
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include "line_ring.h"

static char bufA[64];

static void expectLine(const LineRing<8>& r, uint32_t seq, const char* want) {
  char out[80];
  TEST_ASSERT_TRUE(r.line(seq, out, sizeof out));
  char w[80]; snprintf(w, sizeof w, "%s\n", want);
  TEST_ASSERT_EQUAL_STRING(w, out);
}

void test_zeilen_ablegen_und_lesen() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  r.add("eins", 4); r.add("zwei", 4); r.add("", 0);
  TEST_ASSERT_EQUAL_UINT32(3, r.next());
  TEST_ASSERT_EQUAL_UINT32(0, r.oldest());
  expectLine(r, 0, "eins"); expectLine(r, 1, "zwei"); expectLine(r, 2, "");
  char out[16];
  TEST_ASSERT_FALSE(r.line(3, out, sizeof out));   // noch nicht vorhanden
}

void test_umlauf_alte_zeilen_fallen_heraus_inhalt_bleibt_heil() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);   // 64 Byte
  char s[24];
  for (int i = 0; i < 12; i++) { snprintf(s, sizeof s, "zeile-%02d-abcdefghij", i); r.add(s, strlen(s)); }   // je 19 + 1 Byte: 3 passen (60 <= 64), 4 nicht (80 > 64)
  TEST_ASSERT_EQUAL_UINT32(12, r.next());
  TEST_ASSERT_EQUAL_UINT32(9, r.oldest());
  char out[40];
  TEST_ASSERT_FALSE(r.line(8, out, sizeof out));
  expectLine(r, 9, "zeile-09-abcdefghij"); expectLine(r, 10, "zeile-10-abcdefghij"); expectLine(r, 11, "zeile-11-abcdefghij");
}

void test_index_begrenzt_die_zahl_der_zeilen() {
  static char gross[4096];
  LineRing<4> r; r.attach(gross, sizeof gross);
  for (int i = 0; i < 10; i++) { char s[8]; snprintf(s, sizeof s, "z%d", i); r.add(s, strlen(s)); }
  TEST_ASSERT_EQUAL_UINT32(6, r.oldest());   // nur die letzten 4, obwohl der Puffer mehr fasste
  char out[16];
  TEST_ASSERT_FALSE(r.line(5, out, sizeof out));
  TEST_ASSERT_TRUE(r.line(6, out, sizeof out)); TEST_ASSERT_EQUAL_STRING("z6\n", out);
}

void test_range_ab_nummer_mit_bytegrenze() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  r.add("aaaa", 4); r.add("bbbb", 4); r.add("cccc", 4); r.add("dddd", 4);   // je 5 Byte
  uint32_t from = 99;
  TEST_ASSERT_EQUAL_UINT32(4, r.range(0, 1000, from)); TEST_ASSERT_EQUAL_UINT32(0, from);
  TEST_ASSERT_EQUAL_UINT32(2, r.range(0, 6, from));    // 5 B < 6: zweite Zeile noch dazu, dann Schluss
  TEST_ASSERT_EQUAL_UINT32(4, r.range(2, 1000, from)); TEST_ASSERT_EQUAL_UINT32(2, from);
  TEST_ASSERT_EQUAL_UINT32(4, r.range(4, 1000, from)); TEST_ASSERT_EQUAL_UINT32(4, from);   // nichts Neues: leerer Bereich
  TEST_ASSERT_EQUAL_UINT32(4, r.range(500, 1000, from)); TEST_ASSERT_EQUAL_UINT32(0, from);  // Zähler größer als next: ESP neu gestartet, von vorn
}

void test_range_ueberspringt_herausgefallene_zeilen() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  char s[24];
  for (int i = 0; i < 12; i++) { snprintf(s, sizeof s, "zeile-%02d-abcdefghij", i); r.add(s, strlen(s)); }
  uint32_t from = 0;
  TEST_ASSERT_EQUAL_UINT32(12, r.range(0, 1000, from)); TEST_ASSERT_EQUAL_UINT32(9, from);   // Lücke: ab der ältesten vorhandenen
}

void test_zu_lange_zeile_wird_gekuerzt_und_beschaedigt_nichts() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  r.add("kurz", 4);
  char lang[100]; memset(lang, 'x', sizeof lang);
  r.add(lang, sizeof lang);   // länger als der Puffer: auf cap-1 gekürzt
  char out[100];
  TEST_ASSERT_TRUE(r.line(1, out, sizeof out));
  TEST_ASSERT_EQUAL(64, (int)strlen(out));   // 63 x + '\n'
  TEST_ASSERT_FALSE(r.line(0, out, sizeof out));   // die kurze Zeile wurde dafür überschrieben
}

void test_ausgabe_wird_gekuerzt_wenn_zielpuffer_klein() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  r.add("0123456789", 10);
  char out[6];
  TEST_ASSERT_TRUE(r.line(0, out, sizeof out));
  TEST_ASSERT_EQUAL_STRING("01234", out);
}

void test_detach_attach_alte_zeilen_sind_weg_zaehler_laeuft_weiter() {
  LineRing<8> r; r.attach(bufA, sizeof bufA);
  r.add("alt", 3);
  r.detach();
  uint32_t from = 5;
  TEST_ASSERT_EQUAL_UINT32(1, r.range(0, 1000, from));   // ohne Puffer: nichts lesbar
  TEST_ASSERT_EQUAL_UINT32(1, from);
  r.attach(bufA, sizeof bufA);
  r.add("neu", 3);
  TEST_ASSERT_EQUAL_UINT32(2, r.next());
  TEST_ASSERT_EQUAL_UINT32(1, r.oldest());
  char out[16];
  TEST_ASSERT_FALSE(r.line(0, out, sizeof out));
  TEST_ASSERT_TRUE(r.line(1, out, sizeof out)); TEST_ASSERT_EQUAL_STRING("neu\n", out);
}

void test_viele_zeilen_dauerlauf() {
  LineRing<16> r; r.attach(bufA, sizeof bufA);
  for (int i = 0; i < 5000; i++) {
    char s[24]; int n = snprintf(s, sizeof s, "n=%d", i); r.add(s, (size_t)n);
    char out[32];
    TEST_ASSERT_TRUE(r.line((uint32_t)i, out, sizeof out));
    char w[32]; snprintf(w, sizeof w, "n=%d\n", i);
    TEST_ASSERT_EQUAL_STRING(w, out);
    if (i >= 16) { uint32_t o = r.oldest(); TEST_ASSERT_TRUE(o + 16 >= (uint32_t)i + 1); }
  }
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_zeilen_ablegen_und_lesen);
  RUN_TEST(test_umlauf_alte_zeilen_fallen_heraus_inhalt_bleibt_heil);
  RUN_TEST(test_index_begrenzt_die_zahl_der_zeilen);
  RUN_TEST(test_range_ab_nummer_mit_bytegrenze);
  RUN_TEST(test_range_ueberspringt_herausgefallene_zeilen);
  RUN_TEST(test_zu_lange_zeile_wird_gekuerzt_und_beschaedigt_nichts);
  RUN_TEST(test_ausgabe_wird_gekuerzt_wenn_zielpuffer_klein);
  RUN_TEST(test_detach_attach_alte_zeilen_sind_weg_zaehler_laeuft_weiter);
  RUN_TEST(test_viele_zeilen_dauerlauf);
  return UNITY_END();
}
