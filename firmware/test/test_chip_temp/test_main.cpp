// Native Tests: Chiptemperatur (Glättung, Offset, Überhitzung mit Hysterese).
#include <unity.h>
#include "chip_temp.h"

using namespace sauna;

static void feed(ChipTemp& c, float raw, int n) { for (int i = 0; i < n; i++) c.sample(raw); }

void test_erst_nach_mindestanzahl_gueltig() {
  ChipTemp c;
  TEST_ASSERT_TRUE(isnan(c.value()));
  feed(c, 40.0f, ChipTemp::MIN_SAMPLES - 1);
  TEST_ASSERT_FALSE(c.valid());
  feed(c, 40.0f, 1);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, c.value());
}

void test_sensorfehler_verworfen() {
  ChipTemp c;
  feed(c, 40.0f, 10);
  c.sample(-17.8f); c.sample(148.9f); c.sample(NAN);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, c.value());
}

void test_kalibrierung_offset() {
  ChipTemp c;
  TEST_ASSERT_FALSE(c.calibrate(24.0f));   // ohne Messung nicht möglich
  feed(c, 30.0f, 10);
  TEST_ASSERT_FALSE(c.calibrate(NAN));
  TEST_ASSERT_FALSE(c.calibrate(99.0f));   // unplausible Referenz
  TEST_ASSERT_EQUAL_FLOAT(0.0f, c.offset());
  TEST_ASSERT_TRUE(c.calibrate(24.0f));
  TEST_ASSERT_EQUAL_FLOAT(-6.0f, c.offset());
  TEST_ASSERT_EQUAL_FLOAT(24.0f, c.value());
  feed(c, 40.0f, 200);                     // eingeschwungen
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 34.0f, c.value());
}

void test_ueberhitzung_mit_hysterese() {
  ChipTemp c;
  feed(c, 60.0f, 10);
  TEST_ASSERT_FALSE(c.overheat());
  feed(c, 71.0f, 100);
  TEST_ASSERT_TRUE(c.overheat());
  feed(c, 67.0f, 100);                     // zwischen Warn- und Rückfallschwelle: bleibt
  TEST_ASSERT_TRUE(c.overheat());
  feed(c, 64.0f, 100);
  TEST_ASSERT_FALSE(c.overheat());
}

void test_offset_zaehlt_fuer_ueberhitzung() {
  ChipTemp c;
  c.setOffset(10.0f);
  feed(c, 62.0f, 10);                      // 72 °C kalibriert
  TEST_ASSERT_TRUE(c.overheat());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_erst_nach_mindestanzahl_gueltig);
  RUN_TEST(test_sensorfehler_verworfen);
  RUN_TEST(test_kalibrierung_offset);
  RUN_TEST(test_ueberhitzung_mit_hysterese);
  RUN_TEST(test_offset_zaehlt_fuer_ueberhitzung);
  return UNITY_END();
}
