// Native Tests für RunAssembler (lib/sauna_proto/run_assembler.*): Pausen, Stückelung der UART-Ereignisse, Überlauf, eigene Sendung, zu lange Läufe.
// Der Test gegen die echten Mitschnitte steht in test_replay.
#include <initializer_list>
#include <string.h>
#include <unity.h>
#include "run_assembler.h"
#include "true_frame.h"
#include "values.h"

static const int64_t GAP = 8000;

static size_t frame(std::initializer_list<uint8_t> payload, uint8_t* out, bool le = false) {
  uint8_t p[8]; size_t m = 0; for (uint8_t b : payload) p[m++] = b;
  size_t n = tf::build(p, m, out, 64);
  if (le) { out[1] = tf::LE; out[3] = 0x07; out[4] = 0x0A; uint16_t c = tf::crcXmodem(out + 1, n - 3); out[n - 2] = c >> 8; out[n - 1] = c & 0xFF; }
  return n;
}
static size_t antwort(std::initializer_list<uint8_t> payload, uint8_t* out) {   // Vorspann der LE + Rahmen
  const uint8_t v[5] = {0xCC, 0xCC, 0xCC, 0xCC, 0xF0}; memcpy(out, v, 5);
  return 5 + frame(payload, out + 5, true);
}

void test_telegramm_erst_nach_der_pause() {
  RunAssembler a(GAP); uint8_t f[40]; size_t n = frame({code::Q_STATUS}, f); Telegram t;
  a.feed(f, n, 1000);
  TEST_ASSERT_FALSE(a.poll(1000 + GAP, t));        // genau die Lücke zählt noch nicht
  TEST_ASSERT_TRUE(a.busy());
  TEST_ASSERT_TRUE(a.poll(1000 + GAP + 1, t));
  TEST_ASSERT_EQUAL_INT(1, t.crc_a); TEST_ASSERT_EQUAL_INT(-1, t.crc_b); TEST_ASSERT_EQUAL_INT(code::Q_STATUS, t.code);
  TEST_ASSERT_EQUAL_INT64(1000, t.t_us); TEST_ASSERT_EQUAL_UINT32(1, t.id); TEST_ASSERT_FALSE(t.own);
  TEST_ASSERT_FALSE(a.busy());
  TEST_ASSERT_FALSE(a.poll(99999999, t));          // nichts mehr da
}

void test_antwort_der_le_im_selben_lauf() {   // Pause zwischen Bedienteil und Antwort ca. 2,5-3 ms < Lücke
  RunAssembler a(GAP); uint8_t f[40], r[48]; size_t n = frame({code::Q_IST}, f), m = antwort({code::Q_IST, 0x1A, 0x24}, r); Telegram t;
  a.feed(f, n, 5000); a.feed(r, m, 5000 + 3000);
  TEST_ASSERT_FALSE(a.poll(5000 + 3000 + 100, t));
  TEST_ASSERT_TRUE(a.poll(5000 + 3000 + GAP + 1, t));
  TEST_ASSERT_EQUAL_INT(1, t.crc_a); TEST_ASSERT_EQUAL_INT(1, t.crc_b);
  TEST_ASSERT_EQUAL_UINT8(code::Q_IST, t.b.code());
}

void test_zwei_telegramme_getrennt_durch_die_zykluspause() {
  RunAssembler a(GAP); uint8_t f[40]; size_t n = frame({code::Q_STATUS}, f); Telegram t;
  a.feed(f, n, 0);
  TEST_ASSERT_TRUE(a.poll(20000, t)); TEST_ASSERT_EQUAL_UINT32(1, t.id);
  a.feed(f, n, 498000);
  TEST_ASSERT_TRUE(a.poll(520000, t)); TEST_ASSERT_EQUAL_UINT32(2, t.id); TEST_ASSERT_EQUAL_INT64(498000, t.t_us);
}

void test_bytes_in_beliebigen_stuecken_gleiches_ergebnis() {
  uint8_t f[40], r[48]; size_t n = frame({code::Q_NACHLAUF}, f), m = antwort({code::Q_NACHLAUF, 0, 0, 0, 0, 0, 0}, r);
  uint8_t all[96]; memcpy(all, f, n); memcpy(all + n, r, m);
  for (size_t k = 1; k <= 7; k++) {   // 1 bis 7 Byte je UART-Ereignis
    RunAssembler a(GAP); Telegram t;
    int64_t now = 100;
    for (size_t i = 0; i < n + m; i += k) { a.feed(all + i, (n + m - i) < k ? (n + m - i) : k, now); now += 200; }
    TEST_ASSERT_TRUE(a.poll(now + GAP + 1, t));
    TEST_ASSERT_EQUAL_INT(1, t.crc_a); TEST_ASSERT_EQUAL_INT(1, t.crc_b); TEST_ASSERT_EQUAL_INT(code::Q_NACHLAUF, t.code);
    TEST_ASSERT_EQUAL_INT64(100, t.t_us);
  }
}

void test_ueberlauf_verwirft_den_angefangenen_lauf() {
  RunAssembler a(GAP); uint8_t f[40]; size_t n = frame({code::Q_STATUS}, f); Telegram t;
  a.feed(f, n / 2, 1000);
  a.discard();
  TEST_ASSERT_FALSE(a.busy()); TEST_ASSERT_EQUAL_UINT32(1, a.discarded());
  TEST_ASSERT_FALSE(a.poll(100000, t));            // kein halbes Telegramm
  a.feed(f, n, 200000);
  TEST_ASSERT_TRUE(a.poll(300000, t)); TEST_ASSERT_EQUAL_INT(1, t.crc_a); TEST_ASSERT_EQUAL_INT64(200000, t.t_us);
}

void test_eigene_sendung_als_seite_a_dann_antwort() {
  RunAssembler a(GAP); uint8_t f[40], r[48]; size_t n = frame({code::OFEN, 0x01}, f), m = antwort({code::OFEN, 0x01}, r); Telegram t;
  a.seedOwn(f, n, 7000, 8700);                     // Sendebeginn 7000, Sendeende 8700
  a.feed(r, m, 8700 + 1100);                       // Antwort der LE ab ca. 1,1 ms nach dem Stoppbit
  TEST_ASSERT_TRUE(a.poll(8700 + 1100 + GAP + 1, t));
  TEST_ASSERT_TRUE(t.own); TEST_ASSERT_EQUAL_INT64(7000, t.t_us);
  TEST_ASSERT_EQUAL_INT(1, t.crc_a); TEST_ASSERT_EQUAL_INT(1, t.crc_b); TEST_ASSERT_EQUAL_INT(code::OFEN, t.code);
  a.feed(f, n, 600000);                            // der nächste Lauf ist wieder fremd
  TEST_ASSERT_TRUE(a.poll(700000, t)); TEST_ASSERT_FALSE(t.own);
  uint8_t zu[MAX_HALF + 1] = {0};
  a.seedOwn(zu, sizeof zu, 1, 2);                  // zu lang: wird ignoriert
  TEST_ASSERT_FALSE(a.busy());
}

void test_zu_langer_lauf_wird_gekuerzt_ohne_absturz() {
  RunAssembler a(GAP); uint8_t b[300]; memset(b, 0xAA, sizeof b); Telegram t;
  a.feed(b, sizeof b, 1000);
  TEST_ASSERT_EQUAL_UINT32(1, a.truncated());
  a.feed(b, 10, 1100);
  TEST_ASSERT_EQUAL_UINT32(1, a.truncated());      // je Lauf nur einmal gezählt
  TEST_ASSERT_TRUE(a.poll(100000, t));
  TEST_ASSERT_EQUAL_INT(-1, t.crc_a); TEST_ASSERT_TRUE(t.junk > 0);   // nur Fremdbytes, aber ein Telegramm
  a.feed(b, 10, 200000); TEST_ASSERT_TRUE(a.poll(300000, t));
  a.feed(b, 300, 400000);
  TEST_ASSERT_EQUAL_UINT32(2, a.truncated());
}

void test_leere_zufuhr_startet_keinen_lauf() {
  RunAssembler a(GAP); Telegram t;
  a.feed(nullptr, 5, 1); uint8_t x = 1; a.feed(&x, 0, 1);
  TEST_ASSERT_FALSE(a.busy()); TEST_ASSERT_FALSE(a.poll(1000000, t));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_telegramm_erst_nach_der_pause);
  RUN_TEST(test_antwort_der_le_im_selben_lauf);
  RUN_TEST(test_zwei_telegramme_getrennt_durch_die_zykluspause);
  RUN_TEST(test_bytes_in_beliebigen_stuecken_gleiches_ergebnis);
  RUN_TEST(test_ueberlauf_verwirft_den_angefangenen_lauf);
  RUN_TEST(test_eigene_sendung_als_seite_a_dann_antwort);
  RUN_TEST(test_zu_langer_lauf_wird_gekuerzt_ohne_absturz);
  RUN_TEST(test_leere_zufuhr_startet_keinen_lauf);
  return UNITY_END();
}
