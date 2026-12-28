// Native Tests für die Origin-Prüfung der Web-API (POST mit fremdem Origin gibt 403).
#include <unity.h>
#include "web_origin.h"

void test_ohne_origin_erlaubt() { TEST_ASSERT_TRUE(originAllowed("", "sauna.local")); }

void test_eigene_seite_erlaubt() {
  TEST_ASSERT_TRUE(originAllowed("http://sauna.local", "sauna.local"));
  TEST_ASSERT_TRUE(originAllowed("http://192.0.2.10:80", "192.0.2.10:80"));
}

void test_fremde_seite_abgelehnt() {
  TEST_ASSERT_FALSE(originAllowed("http://evil.example", "sauna.local"));
  TEST_ASSERT_FALSE(originAllowed("http://sauna.local.evil.example", "sauna.local"));
  TEST_ASSERT_FALSE(originAllowed("http://evil.example/http://sauna.local", "sauna.local"));
  TEST_ASSERT_FALSE(originAllowed("http://sauna", "sauna.local"));
  TEST_ASSERT_FALSE(originAllowed("http://sauna.local:8080", "sauna.local"));
}

void test_ohne_schema_abgelehnt() {
  TEST_ASSERT_FALSE(originAllowed("null", "sauna.local"));        // Sandbox-iframe, file://
  TEST_ASSERT_FALSE(originAllowed("sauna.local", "sauna.local"));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ohne_origin_erlaubt);
  RUN_TEST(test_eigene_seite_erlaubt);
  RUN_TEST(test_fremde_seite_abgelehnt);
  RUN_TEST(test_ohne_schema_abgelehnt);
  return UNITY_END();
}
