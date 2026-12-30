// Native Tests: GriffinPlant (Busdaten -> PlantStatus) und Controller-Reset.
#include <unity.h>
#include "griffin_plant.h"
#include "controller.h"
#include "sim_plant.h"
#include "griffin_driver.h"
#include "true_frame.h"
#include "values.h"
#include "telegram.h"
#include <string.h>
#include <vector>

using namespace sauna;

static PlantValues vals(float t, float h, uint8_t st, uint32_t ms) {
  PlantValues v;
  v.tIst.v = t; v.tIst.ms = ms;
  v.hIst.v = h; v.hIst.ms = ms;
  v.statusByte.v = st; v.statusByte.ms = ms;
  return v;
}

void test_status_aus_busdaten() {
  GriffinPlant g;
  g.update(vals(25.8f, 41.0f, 0x00, 1000), 2000);   // 0x00: alles aus (wahre Bytes)
  PlantStatus s = g.status();
  TEST_ASSERT_TRUE(s.valid);
  TEST_ASSERT_EQUAL_FLOAT(25.8f, s.tIst);
  TEST_ASSERT_EQUAL_FLOAT(41.0f, s.hIst);
  TEST_ASSERT_FALSE(s.ofen);
  TEST_ASSERT_FALSE(s.verdampfer);
  TEST_ASSERT_FALSE(s.luefter);
  g.update(vals(60.0f, 40.0f, 0x10, 1000), 2000);   // 0x10: nur Ofen an (lang_01_ein)
  s = g.status();
  TEST_ASSERT_TRUE(s.ofen);
  TEST_ASSERT_FALSE(s.verdampfer);
  TEST_ASSERT_FALSE(s.luefter);
  g.update(vals(60.0f, 40.0f, 0x30, 1000), 2000);   // 0x30: Ofen + Verdampfer
  s = g.status();
  TEST_ASSERT_TRUE(s.ofen);
  TEST_ASSERT_TRUE(s.verdampfer);
  TEST_ASSERT_FALSE(s.luefter);
  g.update(vals(60.0f, 40.0f, 0x99, 1000), 2000);   // 0x99: Nachlauf nach Aus, Ofen aus
  TEST_ASSERT_FALSE(g.status().ofen);
  g.update(vals(60.0f, 40.0f, 0x04, 1000), 2000);   // 0x04: nur Lüfter an
  s = g.status();
  TEST_ASSERT_FALSE(s.ofen);
  TEST_ASSERT_TRUE(s.luefter);
}

void test_status_veraltet_und_leer() {
  GriffinPlant g;
  TEST_ASSERT_FALSE(g.status().valid);   // nie Werte gesehen
  g.update(vals(25.0f, 40.0f, 0x10, 1000), 1000 + 10001);
  PlantStatus s = g.status();
  TEST_ASSERT_FALSE(s.valid);            // Ist-Temperatur älter als 10 s: Bus gilt als weg
  TEST_ASSERT_TRUE(isnan(s.tIst));
  g.update(vals(25.0f, 40.0f, 0x10, 1000), 1000 + 9999);
  TEST_ASSERT_TRUE(g.status().valid);
}

void test_command_wird_nicht_gesendet() {
  GriffinPlant g;
  PlantCommand c; c.mode = PlantMode::HEIZEN; c.tSoll = 80;
  g.command(c);
  TEST_ASSERT_EQUAL_UINT32(1, g.suppressedCommands());
  TEST_ASSERT_EQUAL_FLOAT(80.0f, g.lastCommand().tSoll);   // nur gemerkt, es gibt keinen Sendeweg
}

void test_controller_mit_griffin_beobachtung() {
  GriffinPlant g;
  SimSensors door; MemStorage st;
  SaunaController c(g, door, st);
  g.update(vals(25.0f, 40.0f, 0x10, 1000), 1000);
  c.begin(1000);
  TEST_ASSERT_TRUE(CmdResult::OK == c.submit(Cmd::start(Program::HEISS, Source::WEB), 1000));
  TEST_ASSERT_TRUE(State::AUFHEIZEN == c.snapshot().state);
  TEST_ASSERT_TRUE(g.suppressedCommands() >= 1);   // Sollwert gemerkt, nicht gesendet
  g.update(vals(25.0f, 40.0f, 0x10, 1000), 1000 + 20000);   // Bus verstummt
  c.tick(1000 + 20000);
  TEST_ASSERT_TRUE((c.snapshot().fehler & ERR_BUS) != 0);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == c.snapshot().state);
}

void test_controller_reset() {
  SimPlant p; SimSensors door; MemStorage st;
  SaunaController c(p, door, st);
  c.begin(0);
  c.submit(Cmd::start(Program::HEISS, Source::WEB), 0);
  c.submit(Cmd::simple(CmdType::AUS, Source::WEB), 0);
  TEST_ASSERT_TRUE(c.snapshot().ungeluefet);
  c.reset(1000);
  TEST_ASSERT_TRUE(State::AUS == c.snapshot().state);
  TEST_ASSERT_TRUE(c.snapshot().ungeluefet);   // Merker bleibt
  TEST_ASSERT_TRUE(PlantMode::AUS == p.cmd.mode);
}


// ===================== Schreibweg: Sitzung, Planer, Treiber (docs/de/protokoll.md) =====================
// Rahmen: Griffin-Mitschnitte (Bytes wie in test_proto); die LE-Gegenstelle ist ein Minimalmodell der Schaltbytes aus docs/de/protokoll.md.
static size_t buildFrame(const LinkTx& c, uint8_t* out, size_t cap) { return tf::build(c.p, c.m, out, cap); }
static void expectFrame(const LinkTx& c, std::initializer_list<uint8_t> want) {
  uint8_t o[40]; size_t n = buildFrame(c, o, sizeof o);
  TEST_ASSERT_EQUAL_UINT(want.size(), n);
  size_t i = 0; for (uint8_t b : want) TEST_ASSERT_EQUAL_HEX8(b, o[i++]);
}
// Telegramm so, wie ParseRun es nach einer eigenen Sendung mit Antwort liefert: a = unser Rahmen, b = Antwort der LE (Code + Daten).
static Telegram mkTel(const LinkTx& c, const uint8_t* ans, size_t am, bool own = true) {
  uint8_t d[96]; size_t n = buildFrame(c, d, sizeof d);
  if (ans && am) {
    d[n++] = 0xCC; d[n++] = 0xCC; d[n++] = 0xCC; d[n++] = 0xCC; d[n++] = 0xF0;
    size_t k = tf::build(ans, am, d + n, sizeof d - n);
    d[n + 1] = tf::LE; d[n + 3] = 0x07; d[n + 4] = 0x0A;   // Absender LE
    uint16_t crc = tf::crcXmodem(d + n + 1, k - 3); d[n + k - 2] = crc >> 8; d[n + k - 1] = crc & 0xFF;
    n += k;
  }
  Telegram t; parseRun(d, nullptr, n, t); t.own = own;
  return t;
}
static Telegram mkFremd() { LinkTx c = mkCmd("64", {0x64}); return mkTel(c, nullptr, 0, false); }   // Bedienteil-Abfrage ohne Antwort

struct Sim {   // Treiber + LE-Modell, Takt 1 ms
  GriffinDriver d;
  int64_t us = 100000000;
  uint32_t ms = 100000;
  bool answers = true, reacts = true, keinNachlauf = false, keinVerdampfer = false;   // LE geht nach Ofen aus nicht in den Nachlauf / setzt den Verdampfer nicht
  bool wasserAlarm = false, tankLeer = false;   // LE meldet "Wasser leer" (64, Byte 3 = 0x20); Verdampfer aus quittiert, ein bei leerem Tank löst ihn wieder aus
  float rest = NAN;   // Restdauer in Minuten, die die Antwort auf 64 im Treiber hinterlässt (NAN = unbekannt)
  uint8_t sw = 0;
  std::vector<LinkTx> tx;
  Sim() : d(cfg()) {}
  static DriverConfig cfg() { DriverConfig c; c.quietUs = 1000000; return c; }
  void leReact(const LinkTx& c) {
    if (!reacts) return;
    switch (c.p[0]) {
      case code::OFEN: if (c.p[1]) sw = (sw & 0x80) ? 0x58 : (uint8_t)(sw | 0x10); else if (sw & 0x10) sw = keinNachlauf ? 0x00 : 0x98; break;
      case code::VERDAMPFER: if (keinVerdampfer) break; sw = c.p[1] ? (uint8_t)(sw | 0x20) : (uint8_t)(sw & ~0x20); if (!c.p[1]) wasserAlarm = false; else if (tankLeer) wasserAlarm = true; break;
      case code::LUEFTER: sw = c.p[1] ? (uint8_t)(sw | 0x04) : (uint8_t)(sw & ~0x04); break;
      case code::DAUER: sw = (c.p[1] | c.p[2]) ? (uint8_t)(sw | 0x40) : (uint8_t)(sw & ~0x40); break;
      case code::LICHT: sw = c.p[1] ? (uint8_t)(sw | 0x01) : (uint8_t)(sw & ~0x01); break;
      case code::NACHLAUF_AUS: sw &= 0x01; break;
    }
  }
  void step() {
    us += 1000; ms += 1;
    LinkTx c;
    if (!d.poll(us, ms, c)) return;
    tx.push_back(c);
    if (!answers) { d.onTelegram(mkTel(c, nullptr, 0), us); return; }
    leReact(c);
    uint8_t a[8]; size_t am = c.m; memcpy(a, c.p, c.m);
    if (c.p[0] == code::Q_STATUS) { a[1] = sw; a[2] = 0xB6; a[3] = wasserAlarm ? 0x20 : 0; a[4] = a[5] = a[6] = 0; am = 7;
      PlantValues v; v.statusByte.v = sw; v.statusByte.ms = ms; v.wasserByte.v = a[3]; v.wasserByte.ms = ms; v.tIst.v = 30; v.tIst.ms = ms; if (!isnan(rest)) { v.restMin.v = rest; v.restMin.ms = ms; } d.onValues(v, ms); }
    d.onTelegram(mkTel(c, a, am), us);
  }
  void run(int64_t seconds) { for (int64_t i = 0; i < seconds * 1000; i++) step(); }
  int count(uint8_t code) const { int n = 0; for (auto& t : tx) n += t.p[0] == code; return n; }
};

void test_frames_wie_griffin() {   // von uns gebaute Folgen = Griffin-Rahmen (test_proto, Mitschnitte 14/32a/sauna5)
  PlanOut o; seqOfenEin(o, 60.0f, 0, 10, 2700);   // Nachlaufzeit 45 min wie das Griffin
  TEST_ASSERT_EQUAL(5, o.n);   // 28, 1E, 22 01, 24, 96 (ohne Verdampfer)
  expectFrame(o.cmd[0], {0x54, 0x51, 0x44, 0x09, 0x07, 0x51, 0x28, 0x58, 0x02, 0x34, 0x17});   // 60,0 °C (lang_00)
  expectFrame(o.cmd[3], {0x54, 0x51, 0x48, 0x09, 0x07, 0x51, 0x24, 0x00, 0x00, 0x00, 0x00, 0x8C, 0x0A, 0x47, 0xA3});
  expectFrame(o.cmd[4], {0x54, 0x51, 0x45, 0x09, 0x07, 0x51, 0x96, 0x00, 0x00, 0x01, 0xF4, 0xA3});
  seqOfenEin(o, 60.0f, 0, 10);   // Standard: Nachlaufzeit 0, kein Nachlauf am Programmende (Rahmen aus nachlauf_ohne_8c_2026-12-13)
  expectFrame(o.cmd[3], {0x54, 0x51, 0x48, 0x09, 0x07, 0x51, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x1C});
  seqAus(o, false);
  TEST_ASSERT_EQUAL(2, o.n);
  TEST_ASSERT_TRUE(o.aus);
  expectFrame(o.cmd[0], {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x22, 0x00, 0x06, 0x2D});   // Ofen aus
  expectFrame(o.cmd[1], {0x54, 0x51, 0x44, 0x09, 0x07, 0x51, 0x1E, 0x00, 0x00, 0xE4, 0x46});   // Dauer 0
}

void test_folge_ofen_verdampfer_wie_sauna5() {   // 52 3C, 28 F4 01, 1E 2C 01, 22 01, 50 01, 24, 96
  PlanOut o; seqOfenEin(o, 50.0f, 60.0f, 5);
  TEST_ASSERT_EQUAL(7, o.n);
  const uint8_t want[][3] = {{0x52, 0x3C, 0}, {0x28, 0xF4, 0x01}, {0x1E, 0x2C, 0x01}, {0x22, 0x01, 0}, {0x50, 0x01, 0}};
  for (int i = 0; i < 5; i++) { TEST_ASSERT_EQUAL_HEX8(want[i][0], o.cmd[i].p[0]); TEST_ASSERT_EQUAL_HEX8(want[i][1], o.cmd[i].p[1]); }
  TEST_ASSERT_EQUAL_HEX8(0x01, o.cmd[2].p[2]);
  TEST_ASSERT_EQUAL_HEX8(0x24, o.cmd[5].p[0]);
  TEST_ASSERT_EQUAL_HEX8(0x96, o.cmd[6].p[0]);
}

void test_ohne_arm_nie_senden() {
  Sim s;
  s.d.setDesired([] { PlantCommand c; c.mode = PlantMode::HEIZEN; c.tSoll = 80; c.dauerMin = 60; return c; }(), s.ms);
  s.run(30);
  TEST_ASSERT_EQUAL(0, (int)s.tx.size());
  TEST_ASSERT_FALSE(s.d.sending());
  LinkTx c = mkCmd("x", {0x32, 0x01});
  GriffinLink l; TEST_ASSERT_FALSE(l.enqueue(&c, 1, false, 0));
}

void test_arm_nur_bei_ruhigem_bus() {
  Sim s;
  TEST_ASSERT_TRUE(ArmResult::ZU_FRUEH == s.d.arm(s.us));          // gerade erst angefangen zu beobachten
  s.run(2);
  s.d.onTelegram(mkFremd(), s.us);                                  // Bedienteil sendet
  TEST_ASSERT_TRUE(ArmResult::BEDIENTEIL_AKTIV == s.d.arm(s.us));
  s.run(2);
  TEST_ASSERT_TRUE(ArmResult::OK == s.d.arm(s.us));                // 2 s ohne fremdes Telegramm (quietUs = 1 s) -> frei
}

void test_sitzung_anmeldung_und_raster() {
  Sim s;
  s.run(2); s.d.arm(s.us);
  s.run(20);
  TEST_ASSERT_TRUE(s.tx.size() >= 8);
  TEST_ASSERT_EQUAL_HEX8(0x5C, s.tx[0].p[0]); TEST_ASSERT_EQUAL_HEX8(0x01, s.tx[0].p[1]);
  expectFrame(s.tx[0], {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x5C, 0x01, 0x3D, 0x5A});
  TEST_ASSERT_EQUAL_HEX8(0x9B, s.tx[1].p[0]);
  expectFrame(s.tx[1], {0x54, 0x51, 0x43, 0x09, 0x07, 0x51, 0x9B, 0x03, 0x92, 0xDB});
  TEST_ASSERT_EQUAL_HEX8(0x64, s.tx[2].p[0]); TEST_ASSERT_EQUAL_HEX8(0x65, s.tx[3].p[0]); TEST_ASSERT_EQUAL_HEX8(0x25, s.tx[4].p[0]);
  TEST_ASSERT_EQUAL_HEX8(0x23, s.tx[5].p[0]); TEST_ASSERT_EQUAL_HEX8(0x51, s.tx[6].p[0]);   // erster Zyklus: Soll-Abfragen wie das Bedienteil im Leerlauf
  TEST_ASSERT_EQUAL_HEX8(0x29, s.tx[7].p[0]); TEST_ASSERT_EQUAL_HEX8(0x53, s.tx[8].p[0]);
  TEST_ASSERT_EQUAL_HEX8(0x64, s.tx[9].p[0]);   // danach ohne Befehle: nur die drei Abfragen je 12 Slots (5,97 s)
  TEST_ASSERT_TRUE(s.d.linkOk());
  TEST_ASSERT_EQUAL(0, s.count(0xB7));   // B7 erst nach 62 Slots (30,85 s)
  s.run(20);
  TEST_ASSERT_EQUAL(1, s.count(0xB7));
  TEST_ASSERT_EQUAL(1, s.count(0x29));   // bisher nur der erste Zyklus
  s.run(60);                              // ab dem 10. Zyklus (ca. 60 s) wieder
  TEST_ASSERT_EQUAL(2, s.count(0x29));
  TEST_ASSERT_EQUAL(2, s.count(0x53));
}

void test_befehle_nur_in_freien_slots() {
  Sim s;
  s.run(2); s.d.arm(s.us); s.run(5);
  LinkTx c = mkCmd("l", {0x32, 0x01});
  GriffinLink& l = const_cast<GriffinLink&>(s.d.link());
  TEST_ASSERT_TRUE(l.enqueue(&c, 1, false, s.us));
  size_t before = s.tx.size();
  s.run(8);
  bool gefunden = false;
  for (size_t i = before; i < s.tx.size(); i++) if (s.tx[i].p[0] == 0x32) gefunden = true;
  TEST_ASSERT_TRUE(gefunden);
}

void test_budget_und_aus_ausnahme() {
  LinkConfig lc; lc.cmdBudget = 3;   // Standard ist 0 = kein Budget; hier das Verhalten mit Budget
  GriffinLink l(lc); l.begin(0);
  LinkTx c = mkCmd("l", {0x32, 0x01});
  LinkTx cs[2] = {c, c};
  TEST_ASSERT_TRUE(l.enqueue(cs, 2, false, 0));
  TEST_ASSERT_FALSE(l.enqueue(cs, 2, false, 1000));   // 4 > 3 im Fenster
  TEST_ASSERT_TRUE(l.enqueue(cs, 2, true, 1000));     // Abschalten geht immer
  TEST_ASSERT_TRUE(l.rejected() >= 2);
  TEST_ASSERT_TRUE(l.enqueue(&c, 1, false, 700000000));   // neues Fenster nach 10 min
}

void test_fremder_sender_beendet_sofort() {
  Sim s;
  s.run(2); s.d.arm(s.us); s.run(8);
  TEST_ASSERT_TRUE(s.d.sending());
  s.d.onTelegram(mkFremd(), s.us);
  TEST_ASSERT_FALSE(s.d.sending());
  TEST_ASSERT_TRUE(LinkStop::FREMDER_SENDER == s.d.link().stop());
  size_t n = s.tx.size(); s.run(20);
  TEST_ASSERT_EQUAL((int)n, (int)s.tx.size());   // nichts mehr gesendet
}

void test_sitzung_verloren_wiederanmeldung() {
  Sim s;
  s.run(2); s.d.arm(s.us); s.run(10);
  TEST_ASSERT_TRUE(s.d.linkOk());
  s.answers = false;
  s.run(14);
  TEST_ASSERT_FALSE(s.d.linkOk());                    // 2 Zyklen ohne Antwort
  s.run(15);                                          // 3 Zyklen: verloren
  TEST_ASSERT_TRUE(LinkState::WARTE_NEU == s.d.link().state());
  int anm = s.count(0x5C);
  s.answers = true; s.run(25);                        // nach 10 s Wartezeit Wiederanmeldung, LE antwortet wieder
  TEST_ASSERT_EQUAL(anm + 1, s.count(0x5C));
  TEST_ASSERT_TRUE(s.d.linkOk());
  TEST_ASSERT_TRUE(LinkState::RASTER == s.d.link().state());
}

void test_sitzung_endgueltig_verloren() {
  Sim s;
  s.run(2); s.d.arm(s.us); s.answers = false;
  s.run(400);
  TEST_ASSERT_TRUE(LinkStop::VERLOREN == s.d.link().stop());
  TEST_ASSERT_FALSE(s.d.sending());
  size_t n = s.tx.size(); s.run(30);
  TEST_ASSERT_EQUAL((int)n, (int)s.tx.size());
}

void test_senden_fehler_beendet() {
  Sim s;
  s.run(2); s.d.arm(s.us); s.run(1);
  s.d.sendFailed();
  TEST_ASSERT_TRUE(LinkStop::SENDEFEHLER == s.d.link().stop());
  TEST_ASSERT_FALSE(s.d.sending());
}

static PlantCommand heizen(float t, float h, uint16_t min, bool fan = false) {
  PlantCommand c; c.mode = PlantMode::HEIZEN; c.tSoll = t; c.hSoll = h; c.dauerMin = min; c.luefter = fan; return c;
}

void test_saunagang_ende_zu_ende() {   // Ofen + Verdampfer, Soll-T ändern, Verdampfer aus, Aus
  Sim s;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(50, 60, 5), s.ms);
  s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x70, s.sw);                 // Ofen + Verdampfer + Dauer gesetzt, wie sauna5
  TEST_ASSERT_EQUAL(1, s.count(code::OFEN));
  TEST_ASSERT_FALSE(s.d.planFailed());
  s.run(40);
  TEST_ASSERT_EQUAL(1, s.count(code::OFEN));          // stimmt überein: nichts mehr gesendet
  int t28 = s.count(code::TEMP);
  s.d.setDesired(heizen(60, 60, 5), s.ms); s.run(40);
  TEST_ASSERT_EQUAL(t28 + 1, s.count(code::TEMP));
  s.d.setDesired(heizen(60, 0, 5), s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);                 // Verdampfer aus
  PlantCommand aus; s.d.setDesired(aus, s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);                 // Ofen aus, der automatisch startende Nachlauf wird mit 8C sofort beendet
  TEST_ASSERT_EQUAL(1, s.count(code::NACHLAUF_AUS));
  int o = s.count(code::OFEN); s.run(60);
  TEST_ASSERT_EQUAL(o, s.count(code::OFEN));          // danach kein weiterer Befehl
}

void test_planer_gibt_nach_retries_auf() {
  Sim s;
  s.reacts = false;                                   // LE führt nichts aus
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(70, 0, 30), s.ms);
  s.run(200);
  TEST_ASSERT_EQUAL(3, s.count(code::OFEN));          // maxRetries
  TEST_ASSERT_TRUE(s.d.planFailed());
  s.d.setDesired(heizen(80, 0, 30), s.ms); s.reacts = true; s.run(40);   // neuer Sollwert: neuer Versuch
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
  TEST_ASSERT_FALSE(s.d.planFailed());
}

void test_aus_wird_immer_wiederholt() {
  Sim s;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(70, 0, 30), s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
  s.reacts = false;
  PlantCommand aus; s.d.setDesired(aus, s.ms); s.run(150);
  TEST_ASSERT_TRUE(s.count(code::OFEN) >= 6);         // Abschaltbefehle ohne Limit (1 Ein + mindestens 5 Aus)
}

void test_luefter_und_restdauer_nachfuehren() {
  Sim s;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(70, 0, 30, true), s.ms); s.run(60);
  TEST_ASSERT_EQUAL_HEX8(0x54, s.sw);                 // Ofen + Dauer + Lüfter
  s.d.setDesired(heizen(70, 0, 30, false), s.ms); s.run(30);
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
  // Restdauer der LE weicht ab (Controller-Restzeit geändert): 1E erneut
  PlantValues v; v.statusByte.v = s.sw; v.statusByte.ms = s.ms; v.restMin.v = 30; v.restMin.ms = s.ms; s.d.onValues(v, s.ms);
  int d1 = s.count(code::DAUER);
  s.d.setDesired(heizen(70, 0, 10), s.ms);
  s.run(30);
  TEST_ASSERT_TRUE(s.count(code::DAUER) > d1);
}

void test_ruht_bis_zum_ersten_befehl() {   // Neustart darf eine laufende LE nicht abschalten
  Sim s;
  s.sw = 0x70;                                       // LE läuft (Ofen + Verdampfer), ESP startet mit Soll AUS
  s.d.setDesired(PlantCommand(), s.ms);
  s.run(2); s.d.arm(s.us); s.run(40);
  TEST_ASSERT_TRUE(s.d.idle());
  TEST_ASSERT_EQUAL(0, s.count(code::OFEN));
  TEST_ASSERT_EQUAL_HEX8(0x70, s.sw);
  s.d.setDesired(PlantCommand(), s.ms); s.run(40);   // der Controller sendet sein Start-AUS erneut (Buswiederkehr): das ist kein neuer Befehl
  TEST_ASSERT_TRUE(s.d.idle());
  TEST_ASSERT_EQUAL(0, s.count(code::OFEN));
  TEST_ASSERT_EQUAL_HEX8(0x70, s.sw);
  s.d.setDesired(heizen(60, 0, 20), s.ms); s.run(40);   // erster echter Befehl (anderes Soll): jetzt gilt es
  TEST_ASSERT_FALSE(s.d.idle());
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);                 // Soll heizen ohne Feuchte: Verdampfer aus, Ofen bleibt
}

void test_laufendes_programm_gilt_sofort() {
  Sim s;
  s.d.setDesired(heizen(60, 0, 20), s.ms);          // Live wird mitten im Programm eingeschaltet
  s.run(2); s.d.arm(s.us); s.run(40);
  TEST_ASSERT_FALSE(s.d.idle());
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
}

void test_planer_grenzen() {
  GriffinPlanner p; PlanOut o; LeState le; le.known = true;
  PlantCommand c = heizen(150, 0, 900);                // über den Grenzen: 110 °C, 360 min
  TEST_ASSERT_TRUE(p.step(c, le, 1000, o));
  TEST_ASSERT_EQUAL_HEX8(0x28, o.cmd[0].p[0]); TEST_ASSERT_EQUAL_HEX8(0x4C, o.cmd[0].p[1]); TEST_ASSERT_EQUAL_HEX8(0x04, o.cmd[0].p[2]);   // 1100
  TEST_ASSERT_EQUAL_HEX8(0x60, o.cmd[1].p[1]); TEST_ASSERT_EQUAL_HEX8(0x54, o.cmd[1].p[2]);   // 21600 s = 0x5460
  LeState unbekannt;
  GriffinPlanner q; TEST_ASSERT_FALSE(q.step(c, unbekannt, 1000, o));   // ohne Rückmeldung wird nicht geplant
}

void test_nachlauf_beenden_nur_wenn_gewollt() {
  PlantCommand aus; LeState le; le.known = true; le.sw = 0x98;
  PlanOut o;
  PlanConfig off; off.nachlaufBeenden = false;
  GriffinPlanner p(off); TEST_ASSERT_FALSE(p.step(aus, le, 0, o));
  GriffinPlanner q; TEST_ASSERT_TRUE(q.step(aus, le, 0, o));   // Standard: beenden
  TEST_ASSERT_EQUAL_HEX8(0x8C, o.cmd[0].p[0]); TEST_ASSERT_EQUAL(1, o.cmd[0].m);
}

void test_lueften_startet_nachlauf_gezielt_und_abbrechen_beendet_ihn() {   // (Punkt 2/3)
  Sim s;
  s.run(2); s.d.arm(s.us);
  PlantCommand l; l.mode = PlantMode::LUEFTEN; l.tSoll = 40; l.luefter = true; l.dauerMin = 20;
  s.d.setDesired(l, s.ms); s.run(60);
  TEST_ASSERT_EQUAL_HEX8(0x98, s.sw);                 // Ofen ein, bei Status "ein" wieder aus -> Nachlauf läuft
  TEST_ASSERT_EQUAL(0, s.count(code::NACHLAUF_AUS));  // nicht beendet, solange der Controller lüften will
  TEST_ASSERT_EQUAL(0, s.count(code::LUEFTER));
  int ein = s.count(code::OFEN); s.run(60);
  TEST_ASSERT_EQUAL(ein, s.count(code::OFEN));        // stabil, keine weiteren Befehle
  s.d.setDesired(PlantCommand(), s.ms); s.run(40);    // Abbrechen/Ende: AUS
  TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);
  TEST_ASSERT_EQUAL(1, s.count(code::NACHLAUF_AUS));
}

void test_nachlauf_start_ohne_feste_pause() {   // Ofen aus, sobald der Status "Ofen an" da ist, nicht erst nach 13 s
  Sim s;
  s.run(2); s.d.arm(s.us);
  PlantCommand l; l.mode = PlantMode::LUEFTEN; l.tSoll = 40; l.luefter = true; l.dauerMin = 20;
  s.d.setDesired(l, s.ms);
  int t = 0; while (s.sw != 0x98 && t < 60) { s.run(1); t++; }
  printf("nachlauf nach %d s\n", t);
  TEST_ASSERT_TRUE(t <= 12);                          // Nachlauf läuft nach wenigen Sekunden (vorher > 13 s Pause allein)
  int n24 = 0;
  for (auto& x : s.tx) if (x.p[0] == 0x24) { n24++; TEST_ASSERT_EQUAL_HEX8(0xB0, x.p[5]); TEST_ASSERT_EQUAL_HEX8(0x04, x.p[6]); }   // Nachlaufzeit = Lüftungsdauer 20 min = 1200 s
  TEST_ASSERT_TRUE(n24 >= 1);
}

void test_aus_nach_wartet_beendet_nachlauf_der_le() {   // Controller AUS, LE ging von selbst in den Nachlauf (Punkt 2)
  Sim s;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(60, 0, 10), s.ms); s.run(40);
  s.sw = 0x98;                                        // LE hat selbst auf Nachlauf umgeschaltet (Dauerende)
  s.d.setDesired(PlantCommand(), s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);
}


// --- Neustart bei laufender LE: Controller übernimmt das Programm ---
struct MemoStorage : MemStorage {
  ProgramMemo m; bool has = false; int progSaves = 0;
  bool loadProgram(ProgramMemo& o) override { if (has) o = m; return has; }
  void saveProgram(const ProgramMemo& x) override { m = x; has = true; progSaves++; }
};
struct NeustartLauf {   // Sim (Treiber + LE) + echte GriffinPlant + Controller, Controller-Takt 100 ms
  Sim s; GriffinPlant g; SimSensors door; MemoStorage st; SaunaController c;
  float tIst = 60, hIst = 10;
  float tSollLE = NAN, hSollLE = NAN;   // was die Soll-Abfragen 29/53 der LE gemeldet haben (NAN = noch nicht beantwortet)
  NeustartLauf() : c(g, door, st) { g.setSink(&s.d); }
  void start() { g.update(PlantValues(), s.ms); c.begin(s.ms); s.run(2); s.d.arm(s.us); }
  void lauf(int sek) {
    for (int i = 0; i < sek * 10; i++) {
      for (int k = 0; k < 100; k++) s.step();
      PlantValues v = vals(tIst, hIst, s.sw, s.ms);
      if (s.sw & 0x10) { v.restMin.v = s.rest; v.restMin.ms = s.ms; }
      v.wasserByte.v = s.wasserAlarm ? 0x20 : 0; v.wasserByte.ms = s.ms;
      if (!isnan(tSollLE)) { v.tSoll.v = tSollLE; v.tSoll.ms = s.ms; }
      if (!isnan(hSollLE)) { v.hSoll.v = hSollLE; v.hSoll.ms = s.ms; }
      g.update(v, s.ms); c.tick(s.ms);
    }
  }
};

void test_licht_anzeige_springt_beim_schnellen_umschalten_nicht() {
  NeustartLauf n; n.start(); n.lauf(25);
  TEST_ASSERT_TRUE(CmdResult::OK == n.c.submit(Cmd::licht(true, Source::WEB), n.s.ms)); n.lauf(2);
  TEST_ASSERT_TRUE(CmdResult::OK == n.c.submit(Cmd::licht(false, Source::WEB), n.s.ms));
  for (int i = 0; i < 40; i++) { n.lauf(1); TEST_ASSERT_FALSE(n.c.snapshot().licht); }
  TEST_ASSERT_EQUAL_HEX8(0x00, n.s.sw);
}

void test_neustart_laufende_le_wird_uebernommen_nicht_abgeschaltet() {   // A3
  NeustartLauf n; n.s.sw = 0x50; n.s.rest = 20;       // LE läuft: Ofen + Dauer, 20 min Rest
  n.st.has = true; n.st.m.program = (uint8_t)Program::FREI; n.st.m.tSoll = 55; n.st.m.hSoll = 0; n.st.m.minuten = 30;
  n.start(); n.lauf(40);
  TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x50, n.s.sw, "laufende LE wurde abgeschaltet");
  TEST_ASSERT_EQUAL(0, n.s.count(code::OFEN));
  TEST_ASSERT_TRUE(State::AUFHEIZEN == n.c.snapshot().state || State::BETRIEBSBEREIT == n.c.snapshot().state);
  TEST_ASSERT_EQUAL_FLOAT(55.0f, n.c.snapshot().tSoll);   // Soll aus dem gespeicherten Programm
  TEST_ASSERT_TRUE(n.c.snapshot().restSek <= 20 * 60 && n.c.snapshot().restSek > 19 * 60 - 60);   // Restzeit der LE übernommen, läuft weiter
  TEST_ASSERT_TRUE(CmdResult::OK == n.c.submit(Cmd::simple(CmdType::AUS, Source::WEB), n.s.ms));   // "auch aus ermöglichen"
  n.lauf(40);
  TEST_ASSERT_EQUAL_HEX8(0x00, n.s.sw);
}

void test_neustart_ohne_programmwissen_ist_konservativ() {
  NeustartLauf n; n.s.sw = 0x50; n.s.rest = 20; n.tIst = 63.7f;
  n.start(); n.lauf(40);
  TEST_ASSERT_EQUAL_HEX8(0x50, n.s.sw);
  TEST_ASSERT_EQUAL_FLOAT(63.0f, n.c.snapshot().tSoll);   // abgerundete Ist-Temperatur, nie heißer als jetzt
  TEST_ASSERT_EQUAL_FLOAT(0.0f, n.c.snapshot().hSoll);
}

void test_neustart_le_aus_bleibt_aus_und_vergessen() {
  NeustartLauf n; n.s.sw = 0x00;
  n.st.has = true; n.st.m.program = (uint8_t)Program::FREI; n.st.m.tSoll = 55; n.st.m.minuten = 30;   // veralteter Merker
  n.start(); n.lauf(40);
  TEST_ASSERT_TRUE(State::AUS == n.c.snapshot().state);
  TEST_ASSERT_EQUAL(0, n.s.count(code::OFEN));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Program::KEINS, n.st.m.program);   // nach der Entscheidung gelöscht
}

void test_nachlauf_start_gibt_auf() {   // A4
  Sim s; s.keinNachlauf = true;
  s.run(2); s.d.arm(s.us);
  PlantCommand l; l.mode = PlantMode::LUEFTEN; l.tSoll = 40; l.luefter = true; l.dauerMin = 45;
  s.d.setDesired(l, s.ms); s.run(600);                // 10 min
  char m[64]; snprintf(m, sizeof m, "Ofen-Befehle in 10 min: %d", s.count(code::OFEN));
  TEST_ASSERT_TRUE_MESSAGE(s.count(code::OFEN) <= 8, m);
  TEST_ASSERT_TRUE(s.d.planFailed());
  TEST_ASSERT_EQUAL_STRING("nachlauf start", s.d.planner().failedAction());
}

void test_gescheiterte_aktion_sperrt_nur_sich() {   // A5
  Sim s; s.keinVerdampfer = true; s.rest = 17;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(70, 40, 20), s.ms); s.run(200);
  TEST_ASSERT_TRUE(s.d.planFailed());
  int d0 = s.count(code::DAUER), v0 = s.count(code::VERDAMPFER);
  s.d.setDesired(heizen(70, 40, 90), s.ms); s.run(60);   // Restzeit verlängert (dauerMin zählt nicht zum Vergleich): geht trotzdem an die LE
  TEST_ASSERT_TRUE_MESSAGE(s.count(code::DAUER) > d0, "Dauer nach gescheiterter Aktion nicht mehr nachgeführt");
  TEST_ASSERT_EQUAL(v0, s.count(code::VERDAMPFER));      // die gescheiterte Aktion wird nicht endlos wiederholt
  s.d.setDesired(heizen(70, 40, 90, true), s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x04, s.sw & 0x04);             // Lüfter geht weiter
  PlantCommand aus; s.d.setDesired(aus, s.ms); s.run(60);
  TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);                    // Aus geht immer
}


void test_neustart_wartet_auf_soll_der_le() {   // die Soll-Abfragen kommen im ersten Zyklus; die Übernahme nimmt deren Werte statt zu raten
  NeustartLauf n; n.s.sw = 0x50; n.s.rest = 20; n.tIst = 63.7f;
  n.start(); n.lauf(5);
  TEST_ASSERT_TRUE(State::AUS == n.c.snapshot().state);              // wartet
  TEST_ASSERT_EQUAL_HEX8(0x50, n.s.sw);
  n.tSollLE = 58; n.hSollLE = 20;
  n.lauf(5);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == n.c.snapshot().state || State::BETRIEBSBEREIT == n.c.snapshot().state);
  TEST_ASSERT_EQUAL_FLOAT(58.0f, n.c.snapshot().tSoll);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, n.c.snapshot().hSoll);                // Verdampfer in der LE aus: Feuchte nicht übernehmen
  TEST_ASSERT_EQUAL_HEX8(0x50, n.s.sw);
}

void test_neustart_ohne_antwort_auf_soll_faellt_zurueck() {
  NeustartLauf n; n.s.sw = 0x50; n.s.rest = 20; n.tIst = 63.7f;
  n.start(); n.lauf(25);                                              // nach 15 s Wartezeit: Ist-Werte, konservativ
  TEST_ASSERT_EQUAL_FLOAT(63.0f, n.c.snapshot().tSoll);
  TEST_ASSERT_EQUAL_HEX8(0x50, n.s.sw);
}

void test_le_neu_gestartet_controller_zieht_nach() {   // Netz aus/ein während des Programms: der Controller beendet das Programm, der Planer schaltet nichts wieder ein
  NeustartLauf n; n.s.sw = 0x50; n.s.rest = 20; n.tSollLE = 58; n.hSollLE = 0;
  n.start(); n.lauf(25);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == n.c.snapshot().state || State::BETRIEBSBEREIT == n.c.snapshot().state);
  n.s.sw = 0x00;                                                      // LE aus (z. B. Hauptschalter)
  int o = n.s.count(code::OFEN);
  n.lauf(40);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == n.c.snapshot().state);
  TEST_ASSERT_EQUAL(o, n.s.count(code::OFEN));
  TEST_ASSERT_EQUAL_HEX8(0x00, n.s.sw);
}

void test_wiederaufnahme_nach_verbindungsverlust_ruht() {
  Sim s; s.rest = 20;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(60, 0, 20), s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
  s.answers = false; s.run(300);                                      // LE antwortet nicht mehr: Sitzung verloren
  TEST_ASSERT_FALSE(s.d.sending());
  s.sw = 0x00;                                                        // LE wurde in der Zeit ausgeschaltet
  s.answers = true;
  int o = s.count(code::OFEN);
  TEST_ASSERT_TRUE(ArmResult::OK == s.d.arm(s.us, true)); s.run(60);  // wieder live
  TEST_ASSERT_TRUE(s.d.sending());
  TEST_ASSERT_TRUE(s.d.idle());
  TEST_ASSERT_EQUAL(o, s.count(code::OFEN));                          // schaltet die LE nicht von selbst wieder ein
  s.d.setDesired(heizen(70, 0, 20), s.ms); s.run(40);                 // erst ein geändertes Soll wirkt
  TEST_ASSERT_EQUAL_HEX8(0x50, s.sw);
}

void test_licht_weckt_ruhende_sitzung_nicht() {   // nach Verbindungsverlust: Licht schalten darf den Ofen nicht wieder einschalten
  Sim s; s.rest = 20;
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(60, 0, 20), s.ms); s.run(40);
  s.answers = false; s.run(300);
  s.sw = 0x00; s.answers = true;
  int o = s.count(code::OFEN);
  TEST_ASSERT_TRUE(ArmResult::OK == s.d.arm(s.us, true)); s.run(30);
  PlantCommand c = heizen(60, 0, 14); c.licht = true; c.lichtNr = 1;   // Restzeit wie der Controller: 6 min sind um
  s.d.setDesired(c, s.ms); s.run(40);
  TEST_ASSERT_TRUE(s.d.idle());
  TEST_ASSERT_EQUAL_HEX8(0x01, s.sw);
  TEST_ASSERT_EQUAL(1, s.count(code::LICHT));
  TEST_ASSERT_EQUAL(o, s.count(code::OFEN));
}

void test_licht_in_aus_und_nach_drei_versuchen_aufgeben() {
  Sim s; s.run(2); s.d.arm(s.us); s.run(10);
  PlantCommand c; c.licht = true; c.lichtNr = 1;
  s.d.setDesired(c, s.ms); s.run(20);
  TEST_ASSERT_EQUAL_HEX8(0x01, s.sw);
  s.reacts = false; c.licht = false; c.lichtNr = 2;
  s.d.setDesired(c, s.ms); s.run(120);
  TEST_ASSERT_EQUAL(4, s.count(code::LICHT));   // 1 an + 3 Versuche aus
  TEST_ASSERT_EQUAL(0, s.count(code::OFEN));
}

void test_licht_schnell_an_und_aus_wird_nicht_verschluckt() {   // Status der LE ist beim zweiten Tipp noch alt
  for (int ms = 100; ms <= 7000; ms += 300) {
    Sim s; s.run(2); s.d.arm(s.us); s.run(10);
    PlantCommand c; c.licht = true; c.lichtNr = 1;
    s.d.setDesired(c, s.ms);
    for (int i = 0; i < ms; i++) s.step();
    c.licht = false; c.lichtNr = 2;
    s.d.setDesired(c, s.ms); s.run(40);
    TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);
  }
}

void test_restzeit_aenderung_beendet_ruhen() {
  Sim s; s.sw = 0x50;
  s.d.setDesired(heizen(60, 0, 20), s.ms);
  s.run(2); s.d.arm(s.us, true); s.run(5);
  TEST_ASSERT_TRUE(s.d.idle());
  s.d.setDesired(heizen(60, 0, 10), s.ms);                            // gleiche Sollwerte, Restzeit 10 statt 20 min
  TEST_ASSERT_FALSE(s.d.idle());
}

void test_wasser_leer_warnung_bestaetigen_und_neu_starten() {   // bei Alarm nichts senden, Verdampfer bleibt an; erst "aufgefüllt" schaltet ihn aus und wieder ein
  NeustartLauf n;
  n.start(); n.lauf(25);                                              // LE aus, gültiger Busstand
  n.s.tankLeer = true;                                                // Tank ist leer, der Alarm kommt, sobald der Verdampfer läuft
  TEST_ASSERT_TRUE(CmdResult::OK == n.c.submit(Cmd::startFrei(60, 50, 30, Source::WEB), n.s.ms));
  n.lauf(60);
  TEST_ASSERT_TRUE(n.s.wasserAlarm);
  int verd = n.s.count(code::VERDAMPFER);
  n.lauf(120);
  TEST_ASSERT_EQUAL(verd, n.s.count(code::VERDAMPFER));               // auf den Alarm hin wird nichts gesendet
  TEST_ASSERT_TRUE((n.c.snapshot().fehler & ERR_WASSER) != 0);        // Warnung steht
  TEST_ASSERT_EQUAL_HEX8(0x20, n.s.sw & 0x20);                        // Verdampfer bleibt im Programm an
  TEST_ASSERT_TRUE(n.s.wasserAlarm);
  TEST_ASSERT_TRUE(n.c.snapshot().feuchteAktiv);                      // Programm bleibt Feucht
  TEST_ASSERT_EQUAL_FLOAT(50.0f, n.c.snapshot().hSoll);
  TEST_ASSERT_TRUE(CmdResult::WASSER_LEER == n.c.submit(Cmd::feuchte(40, Source::WEB), n.s.ms));
  n.s.tankLeer = false;                                               // Nutzer füllt nach und bestätigt
  size_t vor = n.s.tx.size();
  TEST_ASSERT_TRUE(CmdResult::OK == n.c.submit(Cmd::simple(CmdType::WASSER_GEFUELLT, Source::WEB), n.s.ms));
  n.lauf(60);
  std::vector<uint8_t> seq;
  for (size_t i = vor; i < n.s.tx.size(); i++) if (n.s.tx[i].p[0] == code::VERDAMPFER || n.s.tx[i].p[0] == code::FEUCHTE || n.s.tx[i].p[0] == code::TEMP) seq.push_back(n.s.tx[i].p[0] == code::VERDAMPFER ? (uint8_t)(0x50 | n.s.tx[i].p[1]) : n.s.tx[i].p[0]);
  TEST_ASSERT_EQUAL(4, (int)seq.size());                              // genau einmal: 50 00, 52, 28, 50 01
  TEST_ASSERT_EQUAL_HEX8(0x50, seq[0]); TEST_ASSERT_EQUAL_HEX8(code::FEUCHTE, seq[1]); TEST_ASSERT_EQUAL_HEX8(code::TEMP, seq[2]); TEST_ASSERT_EQUAL_HEX8(0x51, seq[3]);
  TEST_ASSERT_TRUE((n.c.snapshot().fehler & ERR_WASSER) == 0);
  TEST_ASSERT_FALSE(n.s.wasserAlarm);
  TEST_ASSERT_EQUAL_HEX8(0x20, n.s.sw & 0x20);                        // Verdampfer läuft wieder
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == n.c.submit(Cmd::simple(CmdType::WASSER_GEFUELLT, Source::WEB), n.s.ms));   // ohne Warnung nichts zu bestätigen
}

void test_wasser_bestaetigt_aber_tank_leer_warnt_erneut() {
  NeustartLauf n;
  n.start(); n.lauf(25);
  n.s.tankLeer = true;
  n.c.submit(Cmd::startFrei(60, 50, 30, Source::WEB), n.s.ms);
  n.lauf(150);
  TEST_ASSERT_TRUE((n.c.snapshot().fehler & ERR_WASSER) != 0);
  n.c.submit(Cmd::simple(CmdType::WASSER_GEFUELLT, Source::WEB), n.s.ms);   // bestätigt, obwohl nicht gefüllt
  n.lauf(200);
  TEST_ASSERT_TRUE((n.c.snapshot().fehler & ERR_WASSER) != 0);        // LE meldet den Alarm wieder, Warnung kommt zurück (kein Dauerlauf: erst die nächste Bestätigung versucht es neu)
}

// Ende zu Ende mit echten Bytes (Live-Log 18:55): eigene Abfrage 64/65, Antwort der LE mit Byte 3 = 0x20 -> Dekoder -> GriffinPlant -> Warnung im Snapshot
void test_wasser_leer_echte_bytes_bis_snapshot() {
  static const uint8_t q64[] = {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0x64, 0x07, 0x94, 0xCC, 0xCC, 0xCC, 0xCC, 0xF0,
                                0x54, 0x52, 0x48, 0x07, 0x0A, 0x51, 0x64, 0x30, 0xB6, 0x20, 0x00, 0x0E, 0xFF, 0xC1, 0x2E};
  static const uint8_t q65[] = {0x54, 0x51, 0x42, 0x09, 0x07, 0x51, 0x65, 0x17, 0xB5, 0xCC, 0xCC, 0xCC, 0xCC, 0xF0,
                                0x54, 0x52, 0x48, 0x07, 0x0A, 0x51, 0x65, 0x19, 0x2A, 0x00, 0x00, 0x14, 0x22, 0x68, 0x22};
  ValueDecoder dec; GriffinPlant g; SimSensors door; MemStorage st; SaunaController c(g, door, st);
  uint32_t ms = 100000;
  g.update(dec.values(), ms); c.begin(ms);
  for (int i = 0; i < 30; i++) {   // 15 s, Abfragen alle 0,5 s
    Telegram t; parseRun(i % 2 ? q65 : q64, nullptr, i % 2 ? sizeof q65 : sizeof q64, t); t.own = true;
    TEST_ASSERT_EQUAL(1, t.crc_b);
    dec.update(t, ms);
    for (int k = 0; k < 5; k++) { ms += 100; g.update(dec.values(), ms); c.tick(ms); }
  }
  TEST_ASSERT_TRUE(g.status().wasserLeer);
  TEST_ASSERT_TRUE((c.snapshot().fehler & ERR_WASSER) != 0);
}

void test_heizbits_bis_snapshot() {   // Live-Log Wasseralarm 30 B6 -> Ofen heizt (0x04), Verdampfer an, heizt nicht (0x08 fehlt)
  GriffinPlant g; SimSensors door; MemStorage st; SaunaController c(g, door, st);
  PlantValues v = vals(31, 34, 0x30, 1000); v.heizByte.v = 0xB6; v.heizByte.ms = 1000;
  g.update(v, 1500);
  PlantStatus s = g.status();
  TEST_ASSERT_TRUE(s.heiztOfen); TEST_ASSERT_FALSE(s.heiztVerdampfer); TEST_ASSERT_TRUE(s.verdampfer);
  c.begin(1500); c.tick(1600);
  TEST_ASSERT_TRUE(c.snapshot().heiztOfen); TEST_ASSERT_FALSE(c.snapshot().heiztVerdampfer);
  v.statusByte.v = 0x00; g.update(v, 1700);                          // Schaltbits aus: Heizbits zählen nicht
  TEST_ASSERT_FALSE(g.status().heiztOfen);
}

void test_planer_quittiert_wasseralarm_mit_verdampfer_aus() {   // Alarm allein: kein Verdampferbefehl; Bestätigung (wasserQuit+1): einmal 50 00, 52, 28, 50 01
  GriffinPlanner p; PlanOut o; LeState le; le.known = true; le.sw = 0x70; le.wasserAlarm = true;   // Ofen + Verdampfer (Schaltbit bleibt), Alarm
  PlantCommand c; c.mode = PlantMode::HEIZEN; c.tSoll = 60; c.hSoll = 50; c.dauerMin = 20;
  uint32_t ms = 1000;
  for (int i = 0; i < 6; i++, ms += 10000)
    if (p.step(c, le, ms, o)) for (int k = 0; k < o.n; k++) TEST_ASSERT_NOT_EQUAL(code::VERDAMPFER, o.cmd[k].p[0]);
  c.wasserQuit = 1;
  TEST_ASSERT_TRUE(p.step(c, le, ms, o));
  TEST_ASSERT_EQUAL(4, o.n);
  TEST_ASSERT_EQUAL_HEX8(code::VERDAMPFER, o.cmd[0].p[0]); TEST_ASSERT_EQUAL_HEX8(0x00, o.cmd[0].p[1]);
  TEST_ASSERT_EQUAL_HEX8(code::FEUCHTE, o.cmd[1].p[0]);
  TEST_ASSERT_EQUAL_HEX8(code::TEMP, o.cmd[2].p[0]);
  TEST_ASSERT_EQUAL_HEX8(code::VERDAMPFER, o.cmd[3].p[0]); TEST_ASSERT_EQUAL_HEX8(0x01, o.cmd[3].p[1]);
  le.wasserAlarm = false;
  for (int i = 0; i < 6; i++) { ms += 10000; if (p.step(c, le, ms, o)) for (int k = 0; k < o.n; k++) TEST_ASSERT_NOT_EQUAL(code::VERDAMPFER, o.cmd[k].p[0]); }   // nur einmal
}

// --- GriffinPlant als Sink-Client ---
struct FakeSink : ILinkSink {
  bool on = false, ok = true; int n = 0; PlantCommand last;
  void setDesired(const PlantCommand& c, uint32_t) override { last = c; n++; }
  bool sending() const override { return on; }
  bool linkOk() const override { return ok; }
};

void test_plant_reicht_soll_weiter_und_zaehlt_im_beobachten() {
  GriffinPlant g; FakeSink k; g.setSink(&k);
  g.command(heizen(70, 0, 20));
  TEST_ASSERT_EQUAL(1, k.n);
  TEST_ASSERT_EQUAL_UINT32(1, g.suppressedCommands());   // Sitzung nicht scharf: nur gemerkt
  k.on = true; g.command(heizen(80, 0, 20));
  TEST_ASSERT_EQUAL(2, k.n);
  TEST_ASSERT_EQUAL_UINT32(1, g.suppressedCommands());   // scharf: nicht mehr als unterdrückt gezählt
}

void test_plant_status_ungueltig_bei_busausfall_im_schreibmodus() {
  GriffinPlant g; FakeSink k; g.setSink(&k);
  g.update(vals(25.0f, 40.0f, 0x10, 1000), 2000);
  TEST_ASSERT_TRUE(g.status().valid);
  k.on = true; TEST_ASSERT_TRUE(g.status().valid);
  k.ok = false; TEST_ASSERT_FALSE(g.status().valid);     // LE antwortet nicht mehr
  k.on = false; TEST_ASSERT_TRUE(g.status().valid);      // Beobachten: wie bisher nur die Frische der Werte
}


// --- Abgleich Soll/Ist (SyncState): Licht "LE setzt um" ---
// Ende zu Ende: GriffinPlant über dem Treiber, LE-Modell aus Sim. g.update mit dem Schaltbyte der LE, jede ms.
struct SyncRig {
  Sim s; GriffinPlant g;
  SyncRig() { g.setSink(&s.d); }
  SyncState tick() { g.update(vals(30, 40, s.sw, s.ms), s.ms); return g.status().sync; }
  // Läuft sec Sekunden; liefert, ob das Licht dabei einmal an war (AUSSTEHEND) und den Endzustand
  void lauf(int sec, bool* ausstehend = nullptr) { for (int i = 0; i < sec * 1000; i++) { s.step(); SyncState y = tick(); if (ausstehend && y == SyncState::AUSSTEHEND) *ausstehend = true; } }
  void start() { s.run(2); s.d.arm(s.us); tick(); }
};

void test_sync_ok_im_beobachten_und_ohne_sitzung() {
  GriffinPlant g; FakeSink k; g.setSink(&k);
  g.update(vals(25, 40, 0x00, 1000), 1000);
  g.command(heizen(70, 0, 20)); g.command(heizen(80, 0, 20));
  TEST_ASSERT_EQUAL(SyncState::OK, g.status().sync);   // Sitzung nicht scharf: das Soll wird nie gesendet, also kein Licht
  k.on = true; k.ok = false;
  TEST_ASSERT_EQUAL(SyncState::OK, g.status().sync);   // Bus weg: nur Anzeige, kein Licht
}

void test_sync_start_blinkt_bis_ofen_meldet_dann_haltezeit() {
  GriffinPlant g; FakeSink k; k.on = true; g.setSink(&k);
  g.update(vals(25, 40, 0x00, 1000), 1000);
  g.command(heizen(70, 0, 20)); g.command(heizen(71, 0, 20));   // erste Meldung zählt nicht als Änderung, die zweite schon
  TEST_ASSERT_EQUAL(SyncState::AUSSTEHEND, g.status().sync);    // Ofenbit fehlt
  g.update(vals(25, 40, 0x10, 2000), 2000);
  TEST_ASSERT_EQUAL(SyncState::AUSSTEHEND, g.status().sync);    // Ist passt, aber Haltezeit (3 s) läuft noch
  g.update(vals(25, 40, 0x10, 4500), 4500);
  TEST_ASSERT_EQUAL(SyncState::OK, g.status().sync);
}

void test_sync_stoerung_nach_45s_und_erholung() {
  GriffinPlant g; FakeSink k; k.on = true; g.setSink(&k);
  g.command(heizen(70, 0, 20));
  uint32_t ms = 1000; g.update(vals(25, 40, 0x00, ms), ms);
  g.command(heizen(75, 0, 20));
  for (; ms < 40000; ms += 1000) { g.update(vals(25, 40, 0x00, ms), ms); TEST_ASSERT_EQUAL(SyncState::AUSSTEHEND, g.status().sync); }
  for (; ms < 50000; ms += 1000) g.update(vals(25, 40, 0x00, ms), ms);
  TEST_ASSERT_EQUAL(SyncState::GESTOERT, g.status().sync);
  g.update(vals(25, 40, 0x10, ms), ms); ms += 5000; g.update(vals(25, 40, 0x10, ms), ms);
  TEST_ASSERT_EQUAL(SyncState::OK, g.status().sync);
}

void test_sync_ende_zu_ende_start_und_aus() {
  SyncRig r; r.start();
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
  r.s.d.setDesired(heizen(60, 0, 20), r.s.ms); r.g.command(heizen(60, 0, 20));
  bool an = false; r.lauf(2, &an);
  TEST_ASSERT_TRUE(an);                                          // sofort nach dem Befehl: Licht an
  r.lauf(30);
  TEST_ASSERT_TRUE(r.s.sw & 0x10);
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());                    // Ofen läuft, Licht aus
  PlantCommand aus; r.s.d.setDesired(aus, r.s.ms); r.g.command(aus);
  an = false; r.lauf(2, &an);
  TEST_ASSERT_TRUE(an);
  r.lauf(40);
  TEST_ASSERT_EQUAL_HEX8(0x00, r.s.sw);
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
}

void test_sync_aus_waehrend_startfolge_verwirft_rest_und_endet_ohne_ofen() {   // Aus unmittelbar nach Start, bevor die LE den Ofen meldet
  SyncRig r; r.start();
  r.s.d.setDesired(heizen(60, 0, 20), r.s.ms); r.g.command(heizen(60, 0, 20));
  for (int i = 0; i < 20000 && !(r.s.d.link().queued() > 0 && r.s.count(code::OFEN) == 0); i++) { r.s.step(); r.tick(); }   // Folge vorgemerkt, "Ofen ein" noch nicht gesendet
  TEST_ASSERT_TRUE(r.s.d.link().queued() > 0);
  TEST_ASSERT_FALSE(r.s.sw & 0x10);
  PlantCommand aus; r.s.d.setDesired(aus, r.s.ms); r.g.command(aus);
  TEST_ASSERT_EQUAL(0, r.s.d.link().queued());                   // Rest der Startfolge verworfen
  bool an = false; r.lauf(30, &an);
  TEST_ASSERT_TRUE(an);                                          // blinkt bis der Zustand sicher ist
  TEST_ASSERT_FALSE(r.s.sw & 0x10);                              // Ofen nie angegangen
  TEST_ASSERT_EQUAL(0, r.s.count(code::OFEN));                   // und das Kommando "Ofen ein" wurde nie gesendet
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
}

void test_sync_aus_nachdem_ofen_schon_an_ist_wird_nachgezogen() {   // Ofenbit kommt erst nach dem Aus-Klick
  SyncRig r; r.start();
  r.s.d.setDesired(heizen(60, 0, 20), r.s.ms); r.g.command(heizen(60, 0, 20));
  r.lauf(30);
  PlantCommand aus; r.s.d.setDesired(aus, r.s.ms); r.g.command(aus);
  r.lauf(40);
  TEST_ASSERT_FALSE(r.s.sw & 0x10);
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
}

void test_sync_lueften_und_abbrechen() {
  SyncRig r; r.start();
  PlantCommand l; l.mode = PlantMode::LUEFTEN; l.tSoll = 40; l.luefter = true; l.dauerMin = 20;
  r.s.d.setDesired(l, r.s.ms); r.g.command(l);
  bool an = false; r.lauf(1, &an);
  TEST_ASSERT_TRUE(an);                                          // Nachlauf noch nicht aktiv
  r.lauf(40);
  TEST_ASSERT_TRUE(r.s.sw & 0x80);                               // Nachlauf aktiv
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
  PlantCommand aus; r.s.d.setDesired(aus, r.s.ms); r.g.command(aus);
  an = false; r.lauf(2, &an);
  TEST_ASSERT_TRUE(an);                                          // Nachlauf noch an
  r.lauf(40);
  TEST_ASSERT_FALSE(r.s.sw & 0x80);
  TEST_ASSERT_EQUAL(SyncState::OK, r.tick());
}

void test_sync_stoerung_wenn_le_nicht_reagiert() {
  SyncRig r; r.s.reacts = false; r.start();
  r.s.d.setDesired(heizen(60, 0, 20), r.s.ms); r.g.command(heizen(60, 0, 20));
  r.lauf(30);
  TEST_ASSERT_EQUAL(SyncState::AUSSTEHEND, r.tick());
  r.lauf(30);
  TEST_ASSERT_EQUAL(SyncState::GESTOERT, r.tick());
}

void test_controller_fuellt_dauer_und_sendet_nach_aenderung() {
  SimPlant p; SimSensors door; MemStorage st;
  SaunaController c(p, door, st);
  c.begin(0);
  c.submit(Cmd::start(Program::HEISS, Source::WEB), 0);
  c.tick(0);
  TEST_ASSERT_TRUE(p.cmd.dauerMin > 0);
  uint16_t d0 = p.cmd.dauerMin; int n0 = p.commandCount;
  c.tick(30000); c.tick(60000);
  TEST_ASSERT_EQUAL(n0, p.commandCount);                 // die Zeit läuft normal ab: kein erneutes Senden
  c.tick(120000);
  TEST_ASSERT_EQUAL(n0, p.commandCount);
  TEST_ASSERT_TRUE(d0 >= p.cmd.dauerMin);
}

// --- millis-Überlauf nach 49,7 Tagen: Schreibweg und Übernahme verhalten sich wie sonst ---
void test_zeitueberlauf_saunagang() {
  Sim s; s.ms = 0xFFFFFFFFu - 30000u;                 // Überlauf mitten im Programm
  s.run(2); s.d.arm(s.us);
  s.d.setDesired(heizen(50, 60, 5), s.ms);
  s.run(40);
  TEST_ASSERT_TRUE(s.ms < 100000u);                   // Zähler ist übergelaufen
  TEST_ASSERT_EQUAL_HEX8(0x70, s.sw);
  TEST_ASSERT_EQUAL(1, s.count(code::OFEN));
  s.run(40);
  TEST_ASSERT_EQUAL(1, s.count(code::OFEN));          // nach dem Überlauf kein erneutes Einschalten
  PlantCommand aus; s.d.setDesired(aus, s.ms); s.run(40);
  TEST_ASSERT_EQUAL_HEX8(0x00, s.sw);
}

void test_zeitueberlauf_neustart_uebernahme() {
  NeustartLauf n; n.s.ms = 0xFFFFFFFFu - 5000u; n.s.sw = 0x50; n.s.rest = 20;
  n.st.has = true; n.st.m.program = (uint8_t)Program::FREI; n.st.m.tSoll = 55; n.st.m.hSoll = 0; n.st.m.minuten = 30;
  n.start(); n.lauf(40);
  TEST_ASSERT_EQUAL_HEX8(0x50, n.s.sw);
  TEST_ASSERT_EQUAL(0, n.s.count(code::OFEN));
  TEST_ASSERT_TRUE(n.c.snapshot().restSek <= 20 * 60 && n.c.snapshot().restSek > 19 * 60 - 60);
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_status_aus_busdaten);
  RUN_TEST(test_frames_wie_griffin);
  RUN_TEST(test_folge_ofen_verdampfer_wie_sauna5);
  RUN_TEST(test_ohne_arm_nie_senden);
  RUN_TEST(test_arm_nur_bei_ruhigem_bus);
  RUN_TEST(test_sitzung_anmeldung_und_raster);
  RUN_TEST(test_befehle_nur_in_freien_slots);
  RUN_TEST(test_budget_und_aus_ausnahme);
  RUN_TEST(test_fremder_sender_beendet_sofort);
  RUN_TEST(test_sitzung_verloren_wiederanmeldung);
  RUN_TEST(test_sitzung_endgueltig_verloren);
  RUN_TEST(test_senden_fehler_beendet);
  RUN_TEST(test_saunagang_ende_zu_ende);
  RUN_TEST(test_planer_gibt_nach_retries_auf);
  RUN_TEST(test_aus_wird_immer_wiederholt);
  RUN_TEST(test_luefter_und_restdauer_nachfuehren);
  RUN_TEST(test_planer_grenzen);
  RUN_TEST(test_ruht_bis_zum_ersten_befehl);
  RUN_TEST(test_neustart_laufende_le_wird_uebernommen_nicht_abgeschaltet);
  RUN_TEST(test_neustart_ohne_programmwissen_ist_konservativ);
  RUN_TEST(test_neustart_le_aus_bleibt_aus_und_vergessen);
  RUN_TEST(test_nachlauf_start_gibt_auf);
  RUN_TEST(test_neustart_wartet_auf_soll_der_le);
  RUN_TEST(test_neustart_ohne_antwort_auf_soll_faellt_zurueck);
  RUN_TEST(test_le_neu_gestartet_controller_zieht_nach);
  RUN_TEST(test_wiederaufnahme_nach_verbindungsverlust_ruht);
  RUN_TEST(test_restzeit_aenderung_beendet_ruhen);
  RUN_TEST(test_licht_weckt_ruhende_sitzung_nicht);
  RUN_TEST(test_licht_in_aus_und_nach_drei_versuchen_aufgeben);
  RUN_TEST(test_licht_schnell_an_und_aus_wird_nicht_verschluckt);
  RUN_TEST(test_licht_anzeige_springt_beim_schnellen_umschalten_nicht);
  RUN_TEST(test_wasser_leer_warnung_bestaetigen_und_neu_starten);
  RUN_TEST(test_wasser_bestaetigt_aber_tank_leer_warnt_erneut);
  RUN_TEST(test_wasser_leer_echte_bytes_bis_snapshot);
  RUN_TEST(test_planer_quittiert_wasseralarm_mit_verdampfer_aus);
  RUN_TEST(test_heizbits_bis_snapshot);
  RUN_TEST(test_gescheiterte_aktion_sperrt_nur_sich);
  RUN_TEST(test_laufendes_programm_gilt_sofort);
  RUN_TEST(test_nachlauf_beenden_nur_wenn_gewollt);
  RUN_TEST(test_lueften_startet_nachlauf_gezielt_und_abbrechen_beendet_ihn);
  RUN_TEST(test_nachlauf_start_ohne_feste_pause);
  RUN_TEST(test_aus_nach_wartet_beendet_nachlauf_der_le);
  RUN_TEST(test_plant_reicht_soll_weiter_und_zaehlt_im_beobachten);
  RUN_TEST(test_plant_status_ungueltig_bei_busausfall_im_schreibmodus);
  RUN_TEST(test_sync_ok_im_beobachten_und_ohne_sitzung);
  RUN_TEST(test_sync_start_blinkt_bis_ofen_meldet_dann_haltezeit);
  RUN_TEST(test_sync_stoerung_nach_45s_und_erholung);
  RUN_TEST(test_sync_ende_zu_ende_start_und_aus);
  RUN_TEST(test_sync_aus_waehrend_startfolge_verwirft_rest_und_endet_ohne_ofen);
  RUN_TEST(test_sync_aus_nachdem_ofen_schon_an_ist_wird_nachgezogen);
  RUN_TEST(test_sync_lueften_und_abbrechen);
  RUN_TEST(test_sync_stoerung_wenn_le_nicht_reagiert);
  RUN_TEST(test_controller_fuellt_dauer_und_sendet_nach_aenderung);
  RUN_TEST(test_status_veraltet_und_leer);
  RUN_TEST(test_command_wird_nicht_gesendet);
  RUN_TEST(test_controller_mit_griffin_beobachtung);
  RUN_TEST(test_controller_reset);
  RUN_TEST(test_zeitueberlauf_saunagang);
  RUN_TEST(test_zeitueberlauf_neustart_uebernahme);
  return UNITY_END();
}
