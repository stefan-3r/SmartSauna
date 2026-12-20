// Wiedergabe-Test: echte Mitschnitte (ESP-Logs als .jsonl, die Rohdaten gehören nicht zum Repo) laufen durch parseRun und ValueDecoder.
// Sichert das Refactoring ab: Rahmenerkennung, CRC und Schaltbyte-Folge müssen sich genau wie beim Mitschnitt ergeben.
#include <unity.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "telegram.h"
#include "values.h"
#include "griffin_plant.h"
#include "run_assembler.h"
#include "mitschnitte.h"

static size_t hex(const char* s, uint8_t* out, size_t cap) {
  size_t n = 0;
  while (*s && n < cap) { char* e; long v = strtol(s, &e, 16); if (e == s) break; out[n++] = (uint8_t)v; s = e; }
  return n;
}

// Bytelauf wie im UART-Empfang: Rahmen des Bedienteils, Vorspann der LE, Antwort
static Telegram nachbauen(const RTel& r) {
  uint8_t d[2 * MAX_HALF + 8]; size_t n = hex(r.a, d, MAX_HALF);
  if (*r.b) { const uint8_t v[5] = {0xCC, 0xCC, 0xCC, 0xCC, 0xF0}; memcpy(d + n, v, 5); n += 5; n += hex(r.b, d + n, MAX_HALF); }
  Telegram t; parseRun(d, nullptr, n, t); t.own = r.own; t.t_us = r.t_us;
  return t;
}

void test_rahmen_und_crc_wie_im_mitschnitt() {
  for (const RMitschnitt& m : MITSCHNITTE) {
    for (int i = 0; i < m.n; i++) {
      Telegram t = nachbauen(m.tel[i]);
      char msg[120]; snprintf(msg, sizeof msg, "%s, Telegramm %d", m.name, i);
      TEST_ASSERT_EQUAL_INT_MESSAGE(m.tel[i].crc_a, t.crc_a, msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(m.tel[i].crc_b, t.crc_b, msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(m.tel[i].code, t.code, msg);
    }
  }
}

void test_schaltbyte_folge_wie_im_mitschnitt() {
  for (const RMitschnitt& m : MITSCHNITTE) {
    ValueDecoder dec; RSw folge[256]; int nf = 0;
    for (int i = 0; i < m.n; i++) {
      Telegram t = nachbauen(m.tel[i]);
      uint32_t ms = (uint32_t)(m.tel[i].t_us / 1000);
      dec.update(t, ms);
      const PlantValues& v = dec.values();
      if (t.crc_b == 1 && t.b.code() == code::Q_STATUS) {
        RSw p{(uint8_t)v.statusByte.v, (uint8_t)v.wasserByte.v};
        if (!nf || folge[nf - 1].sw != p.sw || folge[nf - 1].b3 != p.b3) { TEST_ASSERT_TRUE(nf < 256); folge[nf++] = p; }
      }
      if (v.tIst.valid()) TEST_ASSERT_TRUE_MESSAGE(v.tIst.v > -20 && v.tIst.v < 130, m.name);
      if (v.hIst.valid()) TEST_ASSERT_TRUE_MESSAGE(v.hIst.v >= 0 && v.hIst.v <= 100, m.name);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(m.nsw, nf, m.name);
    for (int k = 0; k < nf; k++) { TEST_ASSERT_EQUAL_HEX8_MESSAGE(m.sw[k].sw, folge[k].sw, m.name); TEST_ASSERT_EQUAL_HEX8_MESSAGE(m.sw[k].b3, folge[k].b3, m.name); }
  }
}

void test_wasseralarm_im_mitschnitt_bis_plantstatus() {   // wasser_leer_reset_nachlauf_2026-12-09: der Alarm (64, Byte 3 = 0x20) muss in PlantStatus ankommen
  for (const RMitschnitt& m : MITSCHNITTE) {
    if (strncmp(m.name, "wasser_leer", 11)) continue;
    ValueDecoder dec; sauna::GriffinPlant g; bool alarm = false;
    for (int i = 0; i < m.n; i++) {
      uint32_t ms = (uint32_t)(m.tel[i].t_us / 1000);
      dec.update(nachbauen(m.tel[i]), ms);
      g.update(dec.values(), ms);
      alarm = alarm || g.status().wasserLeer;
    }
    TEST_ASSERT_TRUE(alarm);
    return;
  }
  TEST_FAIL_MESSAGE("Mitschnitt wasser_leer fehlt");
}

// Der UART-Empfang setzt Bytes zu Läufen zusammen (RunAssembler): jedes Telegramm der Mitschnitte, als Bytefolge mit Zeitstempeln eingespeist, muss wieder
// dasselbe Telegramm ergeben. Fremde: Bedienteil, 3 ms Pause, Antwort der LE (mit Vorspann). Eigene: Sendung als Seite a, Antwort 1,1 ms nach dem Stoppbit.
void test_laufzusammensetzung_wie_im_mitschnitt() {
  size_t gesamt = 0, leer = 0;
  for (const RMitschnitt& m : MITSCHNITTE) {
    RunAssembler a(8000);
    for (int i = 0; i < m.n; i++) {
      const RTel& r = m.tel[i];
      if (!*r.a && !*r.b) { leer++; continue; }   // Lauf aus reinen Fremdbytes: die Bytes sind im Mitschnitt nicht erhalten
      uint8_t da[MAX_HALF], db[2 * MAX_HALF + 8];
      size_t na = hex(r.a, da, sizeof da), nb = 0;
      if (*r.b) { const uint8_t v[5] = {0xCC, 0xCC, 0xCC, 0xCC, 0xF0}; memcpy(db, v, 5); nb = 5 + hex(r.b, db + 5, MAX_HALF); }
      int64_t t0 = r.t_us, ende = r.own ? t0 + 1700 : t0;   // Zeitpunkt des letzten Bytes (ab dort läuft die Lücke)
      if (r.own) { a.seedOwn(da, na, t0, t0 + 1700); if (nb) { a.feed(db, nb, t0 + 1700 + 1100); ende = t0 + 1700 + 1100; } }
      else { a.feed(da, na, t0); if (nb) { a.feed(db, nb, t0 + 3000); ende = t0 + 3000; } }
      Telegram t;
      char msg[120]; snprintf(msg, sizeof msg, "%s, Telegramm %d", m.name, i);
      TEST_ASSERT_FALSE_MESSAGE(a.poll(ende + 8000, t), msg);   // genau die Lücke zählt noch nicht
      TEST_ASSERT_TRUE_MESSAGE(a.poll(ende + 8001, t), msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(r.crc_a, t.crc_a, msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(r.crc_b, t.crc_b, msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(r.code, t.code, msg);
      TEST_ASSERT_EQUAL_INT_MESSAGE(r.own ? 1 : 0, t.own ? 1 : 0, msg);
      TEST_ASSERT_EQUAL_INT64_MESSAGE(t0, t.t_us, msg);
      gesamt++;
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, a.truncated(), m.name);   // kein Lauf der Mitschnitte war zu lang für den Puffer
  }
  TEST_ASSERT_TRUE(gesamt > 3000);
  TEST_ASSERT_TRUE(leer * 100 <= gesamt);   // höchstens 1 % ohne Bytes
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rahmen_und_crc_wie_im_mitschnitt);
  RUN_TEST(test_schaltbyte_folge_wie_im_mitschnitt);
  RUN_TEST(test_wasseralarm_im_mitschnitt_bis_plantstatus);
  RUN_TEST(test_laufzusammensetzung_wie_im_mitschnitt);
  return UNITY_END();
}
