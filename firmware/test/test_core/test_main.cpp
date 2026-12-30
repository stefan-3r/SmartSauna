// Native Tests (pio test -e native) für lib/sauna_core: Zustandsautomat, Startprüfung, Fehlerverhalten, ViewModel, gegen SimPlant.
#include "door_input.h"
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include "controller.h"
#include "sum_limit.h"
#include "viewmodel.h"
#include "sim_plant.h"
#include "guarded_storage.h"

using namespace sauna;

struct Rig {
  SimPlant plant;
  SimSensors door;
  MemStorage store;
  SaunaController c;
  uint32_t now = 1000;
  explicit Rig(bool merker = false) : c(plant, door, store) { store.value = merker; store.saves = 0; c.begin(now); }
  void run(uint32_t sek) { for (uint32_t i = 0; i < sek; i++) { plant.advance(1000); now += 1000; c.tick(now); } }
  CmdResult go(const Cmd& cmd) { return c.submit(cmd, now); }
  State st() const { return c.snapshot().state; }
};

static const Source T = Source::TOUCH;

// Zeitstart: Uhrzeit läuft mit, Sekundentakt wie die Anlage
static void laufTag(Rig& r, uint32_t& tag, uint32_t sek) { for (uint32_t i = 0; i < sek; i++) { r.c.setTagSek(tag++ % 86400); r.run(1); } }

void test_heiss_start_aufheizen_betriebsbereit() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, T)));
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  TEST_ASSERT_TRUE(PlantMode::HEIZEN == r.plant.cmd.mode);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, r.plant.cmd.tSoll);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.plant.cmd.hSoll);
  r.run(600);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  r.run(900);   // 20 -> 90 °C bei 0,05 °C/s: 1400 s
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  r.plant.t = 60.0f;   // Aufguss/offene Tür: kein Rückweg nach AUFHEIZEN
  r.run(10);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
}

void test_zeitstart_startet_rueckgerechnet_vor_der_zielzeit() {
  Rig r; uint32_t tag = 10 * 3600;
  r.c.setTagSek(tag);
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::zeitUhr(12 * 60, T)));   // bereit um 12:00, Heiß (Standard)
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::zeitAn(true, T)));
  laufTag(r, tag, 3000);   // 10:50: Startzeit (ca. 11:05) noch nicht erreicht
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAn);
  uint16_t st = r.c.snapshot().zeitStartMin;
  TEST_ASSERT_TRUE(st > 10 * 60 + 50 && st < 11 * 60 + 30);
  laufTag(r, tag, 1500);   // 11:15: gestartet
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAuto);
  TEST_ASSERT_TRUE(ZE_GESTARTET == r.c.snapshot().zeitErg);
  TEST_ASSERT_FALSE(r.c.snapshot().zeitAn);   // einmalig
  TEST_ASSERT_TRUE(Program::HEISS == r.c.snapshot().program);
  TEST_ASSERT_TRUE(r.store.zeit.an == false && r.store.zeitSaves >= 3);
  r.go(Cmd::simple(CmdType::AUS, T)); r.run(1);
  TEST_ASSERT_FALSE(r.c.snapshot().zeitAuto);   // Flag fällt mit dem Programmende
}

void test_zeitstart_verfaellt_wenn_die_sauna_schon_laeuft() {
  Rig r; uint32_t tag = 10 * 3600;
  r.c.setTagSek(tag);
  r.go(Cmd::zeitUhr(12 * 60, T)); r.go(Cmd::zeitAn(true, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, T)));
  laufTag(r, tag, 1800);   // 10:30: Startzeit noch nicht erreicht
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAn);
  laufTag(r, tag, 3000);   // 11:20: Startzeit vorbei, Sauna läuft
  TEST_ASSERT_FALSE(r.c.snapshot().zeitAn);
  TEST_ASSERT_TRUE(ZE_ZUSTAND == r.c.snapshot().zeitErg);
  TEST_ASSERT_TRUE(Program::HEISS == r.c.snapshot().program);
  r.go(Cmd::simple(CmdType::AUS, T)); laufTag(r, tag, 60);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());   // kein neuer Start
}

void test_zeitstart_bleibt_wenn_vorher_ausgeschaltet() {
  Rig r; uint32_t tag = 10 * 3600;
  r.c.setTagSek(tag);
  r.go(Cmd::zeitUhr(12 * 60, T)); r.go(Cmd::zeitAn(true, T));
  r.go(Cmd::start(Program::HEISS, T)); laufTag(r, tag, 600);
  r.go(Cmd::simple(CmdType::AUS, T));
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAn);
  laufTag(r, tag, 6600);   // bis 12:00: der Zeitstart hat normal gestartet
  TEST_ASSERT_TRUE(ZE_GESTARTET == r.c.snapshot().zeitErg);
}

void test_zeitstart_legt_nach_bereit_das_naechste_programm_vor() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T)); r.run(3600);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  TEST_ASSERT_EQUAL_UINT8(2, r.c.snapshot().zeitProg);
  r.go(Cmd::simple(CmdType::AUS, T));
  r.go(Cmd::zeitProg(Program::HEISS, T)); r.go(Cmd::zeitAn(true, T)); r.run(5);
  TEST_ASSERT_EQUAL_UINT8(1, r.c.snapshot().zeitProg);   // eigene Wahl bleibt
}

void test_sync_vom_plant_in_snapshot_und_viewmodel() {
  Rig r; r.run(2);
  TEST_ASSERT_TRUE(SyncState::OK == r.c.snapshot().sync);
  r.plant.sync = SyncState::AUSSTEHEND; r.run(1);
  TEST_ASSERT_TRUE(SyncState::AUSSTEHEND == r.c.snapshot().sync);
  TEST_ASSERT_EQUAL(1, buildViewModel(r.c.snapshot()).sync);
  r.plant.sync = SyncState::GESTOERT; r.run(1);
  TEST_ASSERT_EQUAL(2, buildViewModel(r.c.snapshot()).sync);
  r.plant.busUp = false; r.run(1);
  TEST_ASSERT_TRUE(SyncState::OK == r.c.snapshot().sync);   // Bus weg: nur Anzeige, kein Abgleichslicht
  r.plant.busUp = true; r.plant.sync = SyncState::OK; r.run(1);
  TEST_ASSERT_TRUE(SyncState::OK == r.c.snapshot().sync);
}

void test_viewmodel_zeitstart_chip() {
  SaunaSnapshot s;
  TEST_ASSERT_EQUAL_STRING("", buildViewModel(s).zeitstart);
  s.zeitAn = true; s.zeitMin = 18 * 60; s.zeitProg = 2;
  ViewModel v = buildViewModel(s);
  TEST_ASSERT_EQUAL_STRING("18:00", v.zeitstart); TEST_ASSERT_EQUAL(2, v.zeitProg);
}

void test_zeitstart_feucht_und_manueller_start_loescht_flag() {
  Rig r; uint32_t tag = 6 * 3600;
  r.c.setTagSek(tag);
  r.go(Cmd::zeitUhr(7 * 60, T)); r.go(Cmd::zeitProg(Program::FEUCHT, T)); r.go(Cmd::zeitAn(true, T));
  laufTag(r, tag, 3000);   // Start ca. 06:25, die Feucht-Sauna ist nach 50 min schon bereit
  TEST_ASSERT_TRUE(State::AUS != r.st());
  TEST_ASSERT_TRUE(Program::FEUCHT == r.c.snapshot().program);
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAuto);
  r.go(Cmd::simple(CmdType::AUS, T)); r.run(1);
  r.go(Cmd::simple(CmdType::UEBERSPRINGEN, T)); r.run(1);
  TEST_ASSERT_TRUE(State::AUS == r.st());
  r.go(Cmd::start(Program::HEISS, T));
  TEST_ASSERT_FALSE(r.c.snapshot().zeitAuto);   // manueller Start
}

void test_zeitstart_verfaellt_bei_offener_tuer_bus_und_wasser() {
  for (int fall = 0; fall < 3; fall++) {
    Rig r; uint32_t tag = 6 * 3600;
    r.c.setTagSek(tag);
    r.go(Cmd::zeitUhr(8 * 60, T)); r.go(Cmd::zeitAn(true, T));
    if (fall == 1) r.go(Cmd::zeitProg(Program::FEUCHT, T));
    laufTag(r, tag, 600);   // 06:10, Start erst gegen 07:00
    if (fall == 0) { r.door.present = true; r.door.open = true; }
    if (fall == 1) r.plant.waterEmpty = true;
    if (fall == 2) r.plant.busUp = false;
    laufTag(r, tag, 5400);   // bis 07:40: Startzeit erreicht, Versuch scheitert
    TEST_ASSERT_TRUE(State::AUS == r.st());
    TEST_ASSERT_FALSE(r.c.snapshot().zeitAn);   // verfallen, kein Nachholen
    TEST_ASSERT_TRUE((fall == 0 ? ZE_TUER : fall == 1 ? ZE_WASSER : ZE_BUS) == r.c.snapshot().zeitErg);
    r.door.open = false; r.plant.busUp = true; r.plant.waterEmpty = false; laufTag(r, tag, 10);
    TEST_ASSERT_TRUE(State::AUS == r.st());
  }
}

void test_zeitstart_im_zeitfenster_startet_sofort_auch_nach_neustart() {
  { SimPlant plant; SimSensors door; MemStorage store; SaunaController c(plant, door, store);
    store.hasZeit = true; store.zeit.an = true; store.zeit.min = 7 * 60; store.zeit.prog = 1;   // aus dem Speicher: scharf (Neustart)
    uint32_t now = 1000; c.setTagSek(6 * 3600 + 30 * 60); c.begin(now);   // 06:30, Zielzeit 07:00: mitten im Zeitfenster (Prognose ca. 55 min)
    for (int i = 0; i < 20; i++) { now += 1000; plant.advance(1000); c.setTagSek(6 * 3600 + 30 * 60 + i); c.tick(now); }
    TEST_ASSERT_TRUE(State::AUS != c.snapshot().state);   // Neustart im Zeitfenster verfällt nicht
    TEST_ASSERT_FALSE(c.snapshot().zeitAn);
    TEST_ASSERT_TRUE(c.snapshot().zeitAuto);
    TEST_ASSERT_TRUE(ZE_GESTARTET == c.snapshot().zeitErg); }
  { Rig r; uint32_t tag = 6 * 3600 + 30 * 60;
    r.c.setTagSek(tag);
    r.go(Cmd::zeitUhr(7 * 60, T)); r.go(Cmd::zeitAn(true, T));   // frisch gesetzt im laufenden Fenster: so früh wie möglich
    laufTag(r, tag, 3);
    TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st()); }
}

void test_zeitstart_ohne_uhrzeit_und_ungueltige_werte() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::zeitUhr(1440, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::zeitProg(Program::FREI, T)));
  r.go(Cmd::zeitAn(true, T)); r.go(Cmd::zeitUhr(0, T));
  r.run(4000);   // keine Uhrzeit (SNTP fehlt): nichts startet, bleibt scharf
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAn);
  // nach Neustart bleibt die Einstellung
  SimPlant p2; SimSensors d2; SaunaController c2(p2, d2, r.store); c2.begin(5000);
  TEST_ASSERT_TRUE(c2.snapshot().zeitAn);
  TEST_ASSERT_EQUAL(0, c2.snapshot().zeitMin);
}

static void tuerFenster(bool sensor, int oeffneNachMin, bool erwarteAus) {   // Heiß starten (bereit nach ca. 1400 s), Tür optional einmal öffnen
  Rig r; r.door.present = sensor; r.door.open = false;
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, T)));
  if (oeffneNachMin >= 0) { r.run(oeffneNachMin * 60); r.door.open = true; r.run(2); r.door.open = false; r.run(1); }
  r.run(1400 + 29 * 60 - (oeffneNachMin >= 0 ? oeffneNachMin * 60 + 3 : 0));   // insgesamt bereit + knapp 30 min
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  r.run(3 * 60);           // über bereit + 30 min
  TEST_ASSERT_EQUAL(erwarteAus, State::WARTET_AUF_LUEFTUNG == r.st());
  TEST_ASSERT_EQUAL(erwarteAus, r.c.snapshot().leerlaufAus);
}

void test_leerlauf_abschaltung_niemand_oeffnet_die_tuer() { tuerFenster(true, -1, true); }
void test_leerlauf_keine_abschaltung_wenn_tuer_im_fenster_geoeffnet() { tuerFenster(true, 15, false); }
void test_leerlauf_tuer_in_den_ersten_10_minuten_zaehlt_nicht() { tuerFenster(true, 5, true); }
void test_leerlauf_ohne_tuersensor_keine_abschaltung() { tuerFenster(false, -1, false); }

void test_leerlauf_abschaltung_danach_lueften_wie_beim_ausschalten() {
  Rig r; r.door.present = true;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(1400 + 31 * 60);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());
  r.go(Cmd::start(Program::HEISS, T));   // neuer Start löscht das Flag
  TEST_ASSERT_FALSE(r.c.snapshot().leerlaufAus);
}

void test_laengste_dauer_4_stunden() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(60, 0, 241, T)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::startFrei(60, 0, 240, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::restzeit(241, T)));
  Config c; c.restMaxMin = 720; c.heiss.minuten = 600; c.begrenze();   // alter Speicherstand
  TEST_ASSERT_EQUAL(240, c.restMaxMin); TEST_ASSERT_EQUAL(240, c.heiss.minuten);
}

void test_untergrenzen_40_grad_20_prozent() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(39, 0, 60, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(50, 19, 60, T)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::startFrei(40, 20, 60, T)));
  Config c; c.tMin = 30; c.hMin = 10; c.heiss.tSoll = 30; c.feucht.hSoll = 10; c.luftTempC = 30; c.begrenze();   // alter Speicherstand
  TEST_ASSERT_EQUAL_FLOAT(40, c.tMin); TEST_ASSERT_EQUAL_FLOAT(20, c.hMin);
  TEST_ASSERT_EQUAL_FLOAT(40, c.heiss.tSoll); TEST_ASSERT_EQUAL_FLOAT(20, c.feucht.hSoll);
  TEST_ASSERT_EQUAL_FLOAT(0, c.heiss.hSoll); TEST_ASSERT_EQUAL_FLOAT(40, c.luftTempC);
}

void test_neustart_im_nachlauf_zeigt_lueften() {   // nach dem Neustart fehlte die Lüftungsphase, obwohl die LE noch 18 min nachlief
  SimPlant plant; SimSensors door; MemStorage store; SaunaController c(plant, door, store);
  plant.nachlauf = true; plant.nachlaufMin = 18.0f;
  uint32_t now = 1000; c.begin(now);
  for (int i = 0; i < 5; i++) { now += 1000; c.tick(now); }
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == c.snapshot().state);
  TEST_ASSERT_TRUE(c.snapshot().restSek > 17 * 60 && c.snapshot().restSek <= 18 * 60);
}

void test_feucht_braucht_temperatur_und_feuchte() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::FEUCHT, T)));
  TEST_ASSERT_EQUAL_FLOAT(75.0f, r.plant.cmd.hSoll);
  r.run(800);   // Temperatur 55 °C längst erreicht (700 s), Feuchte 75 % noch nicht (1500 s)
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  r.run(800);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
}

// --- Lernende Schätzung "bis bereit" (eta.h) ---
static const uint32_t KEINE = 0xFFFFFFFFu;

void test_eta_erster_lauf_erst_gemessen_dann_gelernt() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  TEST_ASSERT_EQUAL_UINT32(KEINE, r.c.snapshot().etaSek);   // ohne Erfahrung und ohne Anstieg keine Schätzung
  r.run(120);   // 20 -> 26 °C, 20 s je Kelvin: Rest 64 K = 1280 s
  uint32_t e = r.c.snapshot().etaSek;
  TEST_ASSERT_TRUE(e >= 1260 && e <= 1380);
  TEST_ASSERT_EQUAL_UINT8(0, r.c.snapshot().etaLaeufe);
  r.run(1400);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  TEST_ASSERT_EQUAL_INT(1, r.store.etaSaves);
  TEST_ASSERT_EQUAL_UINT16(1, r.store.eta.n[0]);
  TEST_ASSERT_FLOAT_WITHIN(1.5f, 20.0f, r.store.eta.sek[0]);
}

void test_eta_zweiter_lauf_schaetzt_sofort() {
  MemStorage st; st.hasEta = true; st.eta.sek[0] = 20.0f; st.eta.n[0] = 4;   // aus früheren Läufen
  SimPlant plant; SimSensors door;
  SaunaController c(plant, door, st);
  c.begin(1000);
  c.submit(Cmd::start(Program::HEISS, T), 1000);
  uint32_t e = c.snapshot().etaSek;
  TEST_ASSERT_TRUE(e >= 1380 && e <= 1500);   // 70 K * 20 s = 1400 s
  TEST_ASSERT_EQUAL_UINT8(4, c.snapshot().etaLaeufe);
}

void test_eta_feucht_nimmt_die_laengere_zeit() {
  MemStorage st; st.hasEta = true;
  st.eta.sek[1] = 20.0f; st.eta.n[1] = 5; st.eta.sek[2] = 33.0f; st.eta.n[2] = 5;
  SimPlant plant; SimSensors door;
  SaunaController c(plant, door, st);
  c.begin(1000);
  c.submit(Cmd::start(Program::FEUCHT, T), 1000);
  uint32_t e = c.snapshot().etaSek;   // Temperatur 35 K * 20 = 700 s, Feuchte 45 * 33 = 1485 s
  TEST_ASSERT_TRUE(e >= 1480 && e <= 1560);
}

void test_eta_lernt_nicht_bei_zielaenderung() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(60);
  r.go(Cmd::temperatur(80.0f, T));
  r.run(1400);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  TEST_ASSERT_EQUAL_INT(0, r.store.etaSaves);
}

void test_eta_mittelwert_und_kleine_spruenge() {
  EtaModel m;
  m.learn(0, 600.0f, 30.0f);   // 20 s/K
  m.learn(0, 750.0f, 30.0f);   // 25 s/K -> Mittel 22,5
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22.5f, m.sek[0]);
  m.learn(0, 100.0f, 4.0f);    // Sprung unter 8 K: ignoriert
  TEST_ASSERT_EQUAL_UINT16(2, m.n[0]);
}


// --- Heizmodell ---
void test_modell_heiss_59_min_von_20_auf_90() {   // Fit Heißlauf 18 -> 90 °C in 57 min
  HeizModell m; HeizSim s; s.init(20.0f, 40.0f);
  float t = heizPrognose(m, s, 90.0f, 0.0f, false, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(120.0f, 3530.0f, t);
}

void test_modell_feucht_34_min_55_grad_75_prozent() {   // Fit Feuchtlauf 18 °C / 35 % -> 55 °C / 75 % in 34 min
  HeizModell m; HeizSim s; s.init(18.0f, 35.0f);
  float t = heizPrognose(m, s, 55.0f, 75.0f, true, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(90.0f, 2037.0f, t);
}

// Gemessener Feuchtlauf im 30-s-Raster, nachgespielt mit Beobachter und Tempofaktor wie im Controller.
void test_modell_feucht_prognose_im_gemessenen_lauf() {
  static const uint8_t T[68] = {18, 18, 18, 18, 18, 19, 19, 19, 20, 20, 21, 21, 21, 22, 22, 22, 23, 24, 25, 25, 25, 25, 26, 27, 27, 27, 28, 29, 30, 30, 31, 31, 32, 32, 33, 33, 34, 35, 36, 37, 38, 39, 40, 41, 41, 42, 44, 44, 45, 46, 46, 47, 47, 48, 50, 50, 51, 51, 52, 53, 53, 54, 54, 55, 55, 56, 57, 57};
  static const uint8_t H[68] = {35, 35, 35, 36, 35, 35, 36, 36, 36, 36, 36, 37, 37, 37, 37, 36, 36, 36, 36, 36, 36, 36, 35, 36, 36, 36, 35, 36, 35, 35, 35, 35, 36, 36, 36, 38, 38, 48, 62, 69, 72, 72, 71, 74, 69, 75, 68, 74, 72, 75, 75, 74, 72, 73, 75, 69, 73, 73, 70, 74, 74, 74, 74, 71, 71, 73, 74, 74};
  const float BEREIT = 2037.0f;
  HeizModell m; HeizSim s; s.init(T[0], H[0]);
  HeizSim frei = s;
  for (int t = 1; t <= 1530; t++) {
    frei.step(m, 1.0f, 55.0f, true, true);
    s.step(m, 1.0f, 55.0f, true, true);
    s.korrigiere(m, T[t / 30], H[t / 30], 1.0f);
    s.tempo(frei, T[t / 30], 1.0f);
    if (t == 510 || t == 1020 || t == 1530)   // 25, 50, 75 % des Laufs
      TEST_ASSERT_FLOAT_WITHIN(90.0f, BEREIT - t, heizPrognose(m, s, 55.0f, 75.0f, true, 0.0f));
  }
}

void test_modell_feucht_warmstart_wenig_dampf_fehlt() {   // gemessen: 58 °C / 66 %, bereit nach 154 s
  HeizModell m; HeizSim s; s.init(58.0f, 66.0f);                // Wasser noch heiß, es fehlen nur wenige hPa bis 75 % bei 57 °C
  s.tVerd = m.tSiede; s.siedet = true;
  TEST_ASSERT_FLOAT_WITHIN(70.0f, 150.0f, heizPrognose(m, s, 55.0f, 75.0f, true, 0.0f));
}

void test_modell_neustart_kurz_nach_dampf_ohne_siedezeit() {
  Rig r;
  r.go(Cmd::modell(true, T));
  r.go(Cmd::start(Program::FEUCHT, T));
  r.run(5);
  const uint32_t kalt = r.c.snapshot().etaSek;
  r.run(1800);                                  // über 1,5 * tSiede: es siedet
  r.go(Cmd::simple(CmdType::AUS, T));
  r.run(60);
  r.plant.t = 20.0f; r.plant.h = 35.0f;         // gleiche Messwerte wie beim Kaltstart
  r.go(Cmd::start(Program::FEUCHT, T));
  r.run(5);
  TEST_ASSERT_TRUE(r.c.snapshot().etaSek + 300 < kalt);
}

void test_modell_siedezeit_laeuft_und_endet_mit_der_messung() {
  HeizModell m; HeizSim s; s.init(20.0f, 35.0f);
  for (int i = 0; i < 2000; i++) { s.step(m, 1.0f, 55.0f, false, true); s.korrigiere(m, 20.0f, 35.0f, 1.0f); if (i == 299) {
    TEST_ASSERT_FALSE(s.siedet); TEST_ASSERT_FLOAT_WITHIN(2.0f, 300.0f, s.tVerd); }          // bisherige Laufzeit zählt
    if (i == 1199) { TEST_ASSERT_FALSE(s.siedet); TEST_ASSERT_FLOAT_WITHIN(1.0f, m.tSiede - HeizSim::SIEDE_REST, s.tVerd); } }   // überfällig: noch nicht angenommen
  TEST_ASSERT_TRUE(s.siedet);                                                                 // Rückfall nach 1,5 * tSiede
  HeizSim f; f.init(20.0f, 35.0f);
  f.step(m, 1.0f, 55.0f, true, true); f.korrigiere(m, 20.0f, 35.0f, 1.0f);
  f.step(m, 1.0f, 55.0f, true, true); f.korrigiere(m, 20.0f, 44.0f, 1.0f);                  // Sprung früher als erwartet
  TEST_ASSERT_TRUE(f.siedet);
  float e = f.e;
  f.step(m, 10.0f, 55.0f, true, true);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, e + 10.0f * m.rDampf, f.e);                                // ab jetzt ohne Vorlauf
}

void test_modell_anlauf_nicht_linear_und_feuchte_sinkt_beim_heizen() {
  HeizModell m; HeizSim s; s.init(20.0f, 40.0f);
  for (int i = 0; i < 120; i++) s.step(m, 1.0f, 55.0f, true, true);   // 2 min: Luft kaum warm
  TEST_ASSERT_TRUE(s.T - 20.0f < 1.0f);
  for (int i = 0; i < 780; i++) s.step(m, 1.0f, 55.0f, true, true);   // 15 min: erwärmt, noch kein Dampf
  TEST_ASSERT_TRUE(s.T > 25.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 40.0f, s.rF());                          // Verdampfer vor dem Sieden: rF bleibt
  float e = s.e;
  for (int i = 0; i < 600; i++) s.step(m, 1.0f, 55.0f, true, true);
  TEST_ASSERT_TRUE(s.e > e + 20.0f);                                       // nach dem Sieden steigt der Dampfdruck
  HeizSim o; o.init(20.0f, 40.0f);
  for (int i = 0; i < 900; i++) o.step(m, 1.0f, 90.0f, true, false);
  TEST_ASSERT_TRUE(o.rF() < 30.0f);                                        // ohne Verdampfer: gleicher Dampfdruck, rF sinkt
}

void test_modell_aus_bis_aktiviert() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(60);
  TEST_ASSERT_FALSE(r.c.snapshot().etaModell);
  TEST_ASSERT_FALSE(r.c.snapshot().modellAktiv);
  r.go(Cmd::modell(true, T));
  TEST_ASSERT_TRUE(r.store.modellAktiv);
  r.run(2);
  TEST_ASSERT_TRUE(r.c.snapshot().etaModell);
  TEST_ASSERT_TRUE(r.c.snapshot().modellAktiv);
  ViewModel v = buildViewModel(r.c.snapshot());
  TEST_ASSERT_TRUE(v.etaAnzeige);
  TEST_ASSERT_TRUE(v.etaMin >= 56 && v.etaMin <= 60);          // Prognose bis bereit (Heiß, Fitwerte ca. 59 min)
  TEST_ASSERT_EQUAL_STRING(v.fertigIn, v.restzeit);              // die Restzeitkarte zeigt die Prognose
  TEST_ASSERT_TRUE(v.balkenZeit >= 95);                          // Anfang: Balken voll
  TEST_ASSERT_EQUAL_STRING("", v.bereitUm);                      // ohne Uhrzeit leer
  SaunaSnapshot sn = r.c.snapshot(); sn.uhrMin = 17 * 60 + 50;
  v = buildViewModel(sn);
  char erw[8]; uint32_t t = (sn.uhrMin + v.etaMin) % 1440; snprintf(erw, sizeof erw, "%02u:%02u", (unsigned)(t / 60), (unsigned)(t % 60));
  TEST_ASSERT_EQUAL_STRING(erw, v.bereitUm);
}

void test_modell_prognose_folgt_der_messung() {
  Rig r;   // SimPlant heizt mit 0,05 K/s: Heiß in 1400 s, deutlich schneller als das Modell (3530 s)
  r.go(Cmd::modell(true, T));
  r.go(Cmd::start(Program::HEISS, T));
  r.run(2);
  uint32_t e0 = r.c.snapshot().etaSek;
  TEST_ASSERT_TRUE(e0 >= 3410 && e0 <= 3650);
  r.run(600);
  uint32_t e1 = r.c.snapshot().etaSek;
  TEST_ASSERT_TRUE(e1 < e0 - 600 - 300);   // mehr als die vergangene Zeit weniger: Beobachter zieht die Prognose zur schnelleren Messung
  r.run(500);
  uint32_t e2 = r.c.snapshot().etaSek;
  TEST_ASSERT_TRUE(e2 > 0 && e2 <= 900);
  TEST_ASSERT_TRUE(buildViewModel(r.c.snapshot()).balkenZeit < 40);   // Balken der Restzeitkarte wird mit der Prognose kürzer
}

void test_modell_verdampfer_schaltbit_steuert_dampf() {
  Rig r;
  r.go(Cmd::modell(true, T));
  r.go(Cmd::start(Program::FEUCHT, T));
  r.run(5);
  TEST_ASSERT_TRUE(r.c.snapshot().etaModell);
  r.plant.waterEmpty = true;   // Verdampfer-Schaltbit aus, Feuchte zählt nicht mehr
  r.run(5);
  TEST_ASSERT_TRUE(r.c.snapshot().state == State::AUFHEIZEN);
}

void test_tuer_nur_beim_start() {
  Rig r;
  r.door.present = true; r.door.open = true;
  TEST_ASSERT_TRUE(CmdResult::TUER_OFFEN == r.go(Cmd::start(Program::HEISS, Source::WEB)));
  TEST_ASSERT_TRUE(CmdResult::TUER_OFFEN == r.go(Cmd::start(Program::HEISS, Source::MQTT)));   // Fernstart gesperrt
  TEST_ASSERT_TRUE(State::AUS == r.st());
  r.door.open = false;
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, Source::MQTT)));
  r.door.open = true;   // später geöffnet: keine Reaktion
  r.run(30);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  Rig k;   // ohne Sensor entfällt die Prüfung (Annahme)
  k.door.present = false; k.door.open = true;
  TEST_ASSERT_TRUE(CmdResult::OK == k.go(Cmd::start(Program::HEISS, T)));
}

void test_tuer_display_startet_immer_fernstart_nicht() {
  Rig r;
  r.door.present = true; r.door.open = true;
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, Source::TOUCH)));   // Display: nur Anzeige
  Rig u;   // Sensor ausgefallen
  u.door.present = true; u.door.known = false;
  TEST_ASSERT_TRUE(CmdResult::TUER_UNBEKANNT == u.go(Cmd::start(Program::HEISS, Source::MQTT)));
  TEST_ASSERT_TRUE(CmdResult::TUER_UNBEKANNT == u.go(Cmd::start(Program::HEISS, Source::WEB)));
  TEST_ASSERT_TRUE(State::AUS == u.st());
  TEST_ASSERT_TRUE(CmdResult::OK == u.go(Cmd::start(Program::HEISS, Source::TOUCH)));
  u.run(1);
  TEST_ASSERT_TRUE(u.c.snapshot().tuerSensor);
  TEST_ASSERT_FALSE(u.c.snapshot().tuerBekannt);
  TEST_ASSERT_FALSE(u.c.snapshot().tuerOffen);
  Rig k;   // kein Sensor: das Unbekannt-Flag spielt keine Rolle
  k.door.present = false; k.door.known = false;
  TEST_ASSERT_TRUE(CmdResult::OK == k.go(Cmd::start(Program::HEISS, Source::MQTT)));
}

void test_door_input_frische() {
  DoorInput d;
  TEST_ASSERT_FALSE(d.known(0));                       // nie eine Meldung: unbekannt
  d.set(DoorValue::ZU, 1000);
  TEST_ASSERT_TRUE(d.known(1000)); TEST_ASSERT_FALSE(d.open());
  TEST_ASSERT_TRUE(d.known(1000 + DOOR_TIMEOUT_MS));   // genau 180 s: noch frisch
  TEST_ASSERT_FALSE(d.known(1001 + DOOR_TIMEOUT_MS));  // darüber: unbekannt
  d.set(DoorValue::OFFEN, 500000);
  TEST_ASSERT_TRUE(d.known(500001)); TEST_ASSERT_TRUE(d.open());
  d.set(DoorValue::UNBEKANNT, 500002);
  TEST_ASSERT_FALSE(d.known(500003));                  // unknown aus ioBroker (UNREACH)
  d.set(DoorValue::ZU, 0xFFFFFF00u);                   // Überlauf von millis
  TEST_ASSERT_TRUE(d.known(0xFFFFFF00u + 1000));
  TEST_ASSERT_TRUE(d.known(1000));
}

void test_wasser_leer() {
  Rig r;
  r.plant.waterEmpty = true;
  r.run(1);
  TEST_ASSERT_TRUE(CmdResult::WASSER_LEER == r.go(Cmd::start(Program::FEUCHT, T)));
  TEST_ASSERT_TRUE(CmdResult::WASSER_LEER == r.go(Cmd::startFrei(60, 50, 60, T)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, T)));   // Heiß bleibt möglich
  Rig w;
  TEST_ASSERT_TRUE(CmdResult::OK == w.go(Cmd::start(Program::FEUCHT, T)));
  w.run(10);
  w.plant.waterEmpty = true;   // im Betrieb leer: Soll bleibt (die LE heizt den Verdampfer selbst nicht mehr), Feuchte zählt nicht für "bereit"
  w.run(800);
  TEST_ASSERT_TRUE(w.plant.cmd.hSoll > 0);
  TEST_ASSERT_TRUE(w.c.snapshot().feuchteAktiv);
  TEST_ASSERT_TRUE((w.c.snapshot().fehler & ERR_WASSER) != 0);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == w.st());
}

void test_ausschalten_wartet_dann_lueften_dann_aus() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(10);
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::AUS, T)));
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_TRUE(r.store.value);
  TEST_ASSERT_EQUAL_UINT32(3600, r.c.snapshot().restSek);
  TEST_ASSERT_TRUE(PlantMode::AUS == r.plant.cmd.mode);
  TEST_ASSERT_FALSE(r.plant.cmd.luefter);   // Ausschalten heißt ausschalten
  r.run(3599);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());
  r.run(2);
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.st());
  TEST_ASSERT_TRUE(PlantMode::LUEFTEN == r.plant.cmd.mode);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, r.plant.cmd.tSoll);
  TEST_ASSERT_TRUE(r.plant.cmd.luefter);
  TEST_ASSERT_TRUE(r.c.snapshot().restSek > 2690 && r.c.snapshot().restSek <= 2700);
  r.run(2700);
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_FALSE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_EQUAL(2, r.store.saves);   // gesetzt und gelöscht, sonst nichts geschrieben
}

void test_lueften_wartet_auf_ofen_aus() {   // Nachlauf klappt erst, wenn die LE "Ofen aus" meldet
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(10);
  TEST_ASSERT_TRUE(r.c.snapshot().ofen);
  r.go(Cmd::simple(CmdType::AUS, T));
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::JETZT_LUEFTEN, T)));
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());   // Ofen laut LE noch an: warten
  r.run(1);
  TEST_ASSERT_FALSE(r.c.snapshot().ofen);
  r.run(1);
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.st());
}

void test_ueberspringen_abbrechen_manuell() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == r.go(Cmd::simple(CmdType::UEBERSPRINGEN, T)));
  r.go(Cmd::start(Program::HEISS, T));
  r.go(Cmd::simple(CmdType::AUS, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::UEBERSPRINGEN, T)));
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_FALSE(r.c.snapshot().ungeluefet);

  r.go(Cmd::start(Program::HEISS, T));
  r.go(Cmd::simple(CmdType::AUS, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::JETZT_LUEFTEN, T)));
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.st());
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, T)));
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_FALSE(r.c.snapshot().ungeluefet);

  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::JETZT_LUEFTEN, T)));   // manuell aus AUS, ohne Merker
  TEST_ASSERT_FALSE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::simple(CmdType::AUS, T)));            // AUS in LÜFTEN wie Abbrechen
  TEST_ASSERT_TRUE(State::AUS == r.st());
}

void test_neues_programm_in_wartet_behaelt_merker() {
  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.go(Cmd::simple(CmdType::AUS, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::start(Program::HEISS, T)));
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == r.go(Cmd::start(Program::FEUCHT, T)));   // laufendes Programm nicht überschreiben
}

void test_programmzeit_abgelaufen_und_grenzen() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(200, 0, 10, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(60, 0, 0, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(60, 0, 13 * 60, T)));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(60, 5, 10, T)));
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::startFrei(50, 0, 2, T)));
  r.run(119);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());
  r.run(2);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().ungeluefet);
}

void test_summe_temperatur_feuchte_max_140() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::startFrei(60, 81, 60, T)));   // 141
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::startFrei(60, 80, 60, T)));                 // 140 passt
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::ziele(80, 61, Source::MQTT))); // im Betrieb ebenso, alle Quellen
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::ziele(80, 60, T)));
  Rig f;   // Standardwerte Feucht 55 °C + 75 % = 130 sind zulässig, Heiß ohne Feuchte unbetroffen
  TEST_ASSERT_TRUE(CmdResult::OK == f.go(Cmd::start(Program::FEUCHT, T)));
  Rig h;
  TEST_ASSERT_TRUE(CmdResult::OK == h.go(Cmd::startFrei(110, 0, 60, T)));
}

void test_ui_regel_anderer_wert_wird_verringert() {
  Config cfg;   // Grenze 140
  TempFeuchte a = applySumLimit({90, 75}, Changed::TEMP, cfg);      // Temperatur auf 90 übernommen: Feuchte 75 -> 50
  TEST_ASSERT_EQUAL_FLOAT(90.0f, a.t); TEST_ASSERT_EQUAL_FLOAT(50.0f, a.h);
  TempFeuchte b = applySumLimit({90, 75}, Changed::FEUCHTE, cfg);   // Feuchte auf 75 übernommen: Temperatur 90 -> 65
  TEST_ASSERT_EQUAL_FLOAT(65.0f, b.t); TEST_ASSERT_EQUAL_FLOAT(75.0f, b.h);
  TempFeuchte c = applySumLimit({60, 80}, Changed::TEMP, cfg);      // genau 140: unverändert
  TEST_ASSERT_EQUAL_FLOAT(60.0f, c.t); TEST_ASSERT_EQUAL_FLOAT(80.0f, c.h);
  TempFeuchte d = applySumLimit({100, 0}, Changed::TEMP, cfg);      // ohne Feuchte keine Regel
  TEST_ASSERT_EQUAL_FLOAT(100.0f, d.t); TEST_ASSERT_EQUAL_FLOAT(0.0f, d.h);
  TempFeuchte e = applySumLimit({110, 100}, Changed::TEMP, cfg);    // Feuchte 30 (>= Mindestfeuchte)
  TEST_ASSERT_EQUAL_FLOAT(30.0f, e.h);
  TempFeuchte f = applySumLimit({110, 100}, Changed::FEUCHTE, cfg); // Temperatur 40 (>= Mindesttemperatur)
  TEST_ASSERT_EQUAL_FLOAT(40.0f, f.t);
  Rig r;   // angepasste Werte nimmt der Controller an
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::startFrei(a.t, a.h, 60, T)));
}

void test_restzeit_und_ziele_im_betrieb() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == r.go(Cmd::restzeit(30, T)));
  r.go(Cmd::start(Program::HEISS, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::restzeit(30, Source::MQTT)));
  TEST_ASSERT_EQUAL_UINT32(1800, r.c.snapshot().restSek);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::restzeit(0, T)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::ziele(70, 40, T)));   // Heiß: Feuchte wird ignoriert
  TEST_ASSERT_EQUAL_FLOAT(70.0f, r.c.snapshot().tSoll);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.c.snapshot().hSoll);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, r.plant.cmd.tSoll);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::ziele(150, 0, T)));
}

void test_einzelziele_temperatur_und_feuchte() {
  Rig r;
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == r.go(Cmd::temperatur(70, Source::MQTT)));
  TEST_ASSERT_TRUE(CmdResult::FALSCHER_ZUSTAND == r.go(Cmd::feuchte(40, Source::MQTT)));
  r.go(Cmd::start(Program::HEISS, T));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::temperatur(70, Source::MQTT)));
  TEST_ASSERT_EQUAL_FLOAT(70.0f, r.c.snapshot().tSoll);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.c.snapshot().hSoll);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::feuchte(40, Source::MQTT)));   // Heiß hat keine Feuchte
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::temperatur(150, Source::MQTT)));
  r.go(Cmd::simple(CmdType::AUS, T));
}

void test_einzelziele_summengrenze_ohne_automatik() {
  Rig r;
  r.go(Cmd::startFrei(55, 75, 60, T));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::temperatur(90, Source::MQTT)));   // 90 + 75 > 140, kein Mitziehen der Feuchte
  TEST_ASSERT_EQUAL_FLOAT(55.0f, r.c.snapshot().tSoll);
  TEST_ASSERT_EQUAL_FLOAT(75.0f, r.c.snapshot().hSoll);
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::feuchte(30, Source::MQTT)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::temperatur(90, Source::MQTT)));
  TEST_ASSERT_EQUAL_FLOAT(90.0f, r.plant.cmd.tSoll);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, r.plant.cmd.hSoll);
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::feuchte(0, Source::MQTT)));   // Frei: Feuchte 0 = nur Ofen
}

void test_feucht_programm_feuchte_nicht_null() {
  Rig r;
  r.go(Cmd::start(Program::FEUCHT, T));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.go(Cmd::feuchte(0, Source::MQTT)));
  TEST_ASSERT_TRUE(CmdResult::OK == r.go(Cmd::feuchte(60, Source::MQTT)));
}

void test_tuer_im_snapshot() {
  Rig r;
  TEST_ASSERT_FALSE(r.c.snapshot().tuerSensor);   // kein Sensor: Zustand unbekannt
  r.door.present = true; r.door.open = false;
  r.run(1);
  TEST_ASSERT_TRUE(r.c.snapshot().tuerSensor);
  TEST_ASSERT_FALSE(r.c.snapshot().tuerOffen);
  r.door.open = true;
  r.run(1);
  TEST_ASSERT_TRUE(r.c.snapshot().tuerOffen);
}

void test_busausfall_nur_anzeigen_und_weiterlaufen() {
  Rig k;
  k.plant.busUp = false;
  k.run(1);
  TEST_ASSERT_TRUE(CmdResult::BUS_AUSGEFALLEN == k.go(Cmd::start(Program::HEISS, T)));   // Annahme: kein Start ohne Bus

  Rig r;
  r.go(Cmd::start(Program::HEISS, T));
  r.run(100);
  int sent = r.plant.commandCount;
  r.plant.busUp = false;
  r.run(60);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());   // kein Eingriff
  TEST_ASSERT_TRUE((r.c.snapshot().fehler & ERR_BUS) != 0);
  TEST_ASSERT_EQUAL(sent, r.plant.commandCount);
  TEST_ASSERT_TRUE(r.c.snapshot().restSek <= 10800 - 160);   // Timer läuft weiter (Annahme: eigener Timer)
  r.plant.busUp = true;
  r.run(1);
  TEST_ASSERT_EQUAL_UINT8(0, r.c.snapshot().fehler);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.st());   // Programm läuft weiter
  TEST_ASSERT_TRUE(r.plant.commandCount > sent);  // Sollwerte nach Wiederkehr erneut gesendet
}

void test_merker_ueberlebt_neustart() {
  Rig r(true);
  TEST_ASSERT_TRUE(State::AUS == r.st());
  TEST_ASSERT_TRUE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_EQUAL(0, r.store.saves);   // Laden schreibt nichts
}

void test_snapshot_seq_nur_bei_aenderung() {
  Rig r;
  uint32_t s0 = r.c.snapshot().seq;
  r.run(5);
  TEST_ASSERT_EQUAL_UINT32(s0, r.c.snapshot().seq);
  r.go(Cmd::start(Program::HEISS, T));
  TEST_ASSERT_TRUE(r.c.snapshot().seq > s0);
}

void test_format_hm() {
  char b[8];
  formatHM(b, sizeof b, 0);     TEST_ASSERT_EQUAL_STRING("0:00", b);
  formatHM(b, sizeof b, 1);     TEST_ASSERT_EQUAL_STRING("0:01", b);
  formatHM(b, sizeof b, 60);    TEST_ASSERT_EQUAL_STRING("0:01", b);
  formatHM(b, sizeof b, 61);    TEST_ASSERT_EQUAL_STRING("0:02", b);
  formatHM(b, sizeof b, 2280);  TEST_ASSERT_EQUAL_STRING("0:38", b);
  formatHM(b, sizeof b, 10800); TEST_ASSERT_EQUAL_STRING("3:00", b);
}

void test_viewmodel() {
  Rig r;
  ViewModel v0 = buildViewModel(r.c.snapshot());
  TEST_ASSERT_TRUE(State::AUS == v0.screen);
  TEST_ASSERT_EQUAL_STRING("20", v0.istTemp);
  TEST_ASSERT_EQUAL_STRING("", v0.restzeit);
  r.go(Cmd::start(Program::HEISS, T));
  r.run(60);
  ViewModel v = buildViewModel(r.c.snapshot());
  TEST_ASSERT_TRUE(Symbol::FLAMME == v.modus);
  TEST_ASSERT_FALSE(v.zeigeFeuchte);
  TEST_ASSERT_TRUE(v.ziele);
  TEST_ASSERT_EQUAL_STRING("90", v.sollTemp);
  TEST_ASSERT_EQUAL_STRING("23", v.istTemp);   // 20 + 60 s * 0,05 °C/s
  TEST_ASSERT_EQUAL_STRING("2:59", v.restzeit);
  TEST_ASSERT_TRUE(v.balkenTemp >= 3 && v.balkenTemp <= 5);   // 3 von 70 K
  TEST_ASSERT_FALSE(v.veraltet);
  r.plant.busUp = false;
  r.run(1);
  TEST_ASSERT_TRUE(buildViewModel(r.c.snapshot()).busStoerung);
  TEST_ASSERT_TRUE(buildViewModel(r.c.snapshot()).veraltet);

  Rig f;
  f.go(Cmd::start(Program::FEUCHT, T));
  ViewModel vf = buildViewModel(f.c.snapshot());
  TEST_ASSERT_TRUE(Symbol::TROPFEN == vf.modus);
  TEST_ASSERT_TRUE(vf.zeigeFeuchte);
  TEST_ASSERT_EQUAL_STRING("75", vf.sollFeuchte);
}

// --- millis-Überlauf nach 49,7 Tagen ---
void test_zeitueberlauf_programm_und_tuer() {
  SimPlant plant; SimSensors door; MemStorage store; SaunaController c(plant, door, store);
  uint32_t now = 0xFFFFFFFFu - 600000u;               // Überlauf 10 min nach dem Start
  c.begin(now);
  Cmd s = Cmd::start(Program::HEISS, Source::TOUCH);
  TEST_ASSERT_TRUE(CmdResult::OK == c.submit(s, now));
  uint32_t rest0 = c.snapshot().restSek;
  for (int i = 0; i < 1500; i++) { plant.advance(1000); now += 1000; c.tick(now); }
  TEST_ASSERT_TRUE(now < 1000000u);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == c.snapshot().state);
  TEST_ASSERT_TRUE(c.snapshot().restSek < rest0 && c.snapshot().restSek > rest0 - 1510);   // Restzeit läuft über den Überlauf normal weiter
  DoorInput d; uint32_t t = 0xFFFFFFFFu - 1000u;
  d.set(DoorValue::ZU, t);
  TEST_ASSERT_TRUE(d.known(t + 2000u));
  TEST_ASSERT_TRUE(d.known(t + DOOR_TIMEOUT_MS));
  TEST_ASSERT_FALSE(d.known(t + DOOR_TIMEOUT_MS + 1u));
}

void test_gang_und_eta_wartung() {   // Startbildschirm hebt das andere Programm als den zuletzt erreichten Gang hervor; gelernte Zeiten lassen sich zurücksetzen
  Rig r;
  TEST_ASSERT_EQUAL_UINT8(2, r.c.snapshot().letzterGang);                 // Vorgabe: zuletzt Feucht
  r.c.setLetzterGang(1); r.run(1);
  TEST_ASSERT_EQUAL_UINT8(1, r.c.snapshot().letzterGang);
  TEST_ASSERT_EQUAL_UINT8(1, r.store.gang);                                // gespeichert
  r.c.setLetzterGang(7); r.run(1);
  TEST_ASSERT_EQUAL_UINT8(1, r.c.snapshot().letzterGang);                 // ungültig: unverändert
  r.go(Cmd::start(Program::HEISS, T)); r.run(1500);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.st());
  TEST_ASSERT_TRUE(r.c.etaModel().n[0] >= 1);                              // Lauf wurde gelernt
  r.c.etaZuruecksetzen(0);
  TEST_ASSERT_EQUAL_UINT16(0, r.c.etaModel().n[0]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.c.etaModel().sek[0]);
  TEST_ASSERT_EQUAL_UINT16(0, r.store.eta.n[0]);                           // auch im Speicher
  r.c.setLetzterGang(2); r.c.ladeGespeichertes();                          // neu laden ändert nichts am Gespeicherten
  TEST_ASSERT_EQUAL_UINT8(2, r.store.gang);
}

// --- GuardedStorage: Simulation speichert den Controller-Zustand nicht ---
void test_guard_laden_immer_zustand_gesperrt_einstellungen_durch() {
  MemStorage st; st.gang = 1; st.eta.n[1] = 3; st.hasEta = true; st.value = true;
  GuardedStorage g(st);
  TEST_ASSERT_EQUAL_UINT8(1, g.loadLetzterGang());   // Laden geht immer durch
  EtaModel m; TEST_ASSERT_TRUE(g.loadEta(m)); TEST_ASSERT_EQUAL_UINT16(3, m.n[1]);
  TEST_ASSERT_TRUE(g.loadUngeluefet());
  g.setBlocked(true);
  g.saveLetzterGang(2); g.saveUngeluefet(false); g.saveEta(EtaModel()); g.saveProgram(ProgramMemo()); ZeitStart z; z.an = true; g.saveZeitStart(z);
  TEST_ASSERT_EQUAL_UINT8(1, st.gang); TEST_ASSERT_TRUE(st.value); TEST_ASSERT_EQUAL_UINT16(3, st.eta.n[1]);
  TEST_ASSERT_EQUAL(0, st.gangSaves); TEST_ASSERT_EQUAL(0, st.saves); TEST_ASSERT_EQUAL(0, st.etaSaves); TEST_ASSERT_EQUAL(0, st.zeitSaves);
  TEST_ASSERT_EQUAL_UINT32(5, g.dropped());
  g.saveModellAktiv(true);                           // Einstellung: auch gesperrt durchgereicht
  TEST_ASSERT_TRUE(st.modellAktiv);
  g.setBlocked(false);
  g.saveLetzterGang(2); g.saveZeitStart(z);
  TEST_ASSERT_EQUAL_UINT8(2, st.gang); TEST_ASSERT_EQUAL(1, st.gangSaves); TEST_ASSERT_EQUAL(1, st.zeitSaves);
}

struct SimLauf {   // Controller über den Dekorator, wie im ControlRunner: Heiß-Lauf bis "bereit"
  SimPlant plant; SimSensors door; MemStorage st; GuardedStorage g{st}; SaunaController c{plant, door, g};
  uint32_t now = 1000;
  explicit SimLauf(bool gesperrt) { g.setBlocked(gesperrt); c.begin(now); }
  void heissBisBereit() { c.submit(Cmd::start(Program::HEISS, Source::TOUCH), now); for (int i = 0; i < 1500; i++) { plant.advance(1000); now += 1000; c.tick(now); } }
};

void test_sim_lauf_gesperrt_veraendert_gespeichertes_nicht() {   // der Vorfall Sim-Heiß setzte den Gang auf Heiß und lernte eine Zeit
  SimLauf r(true);
  r.heissBisBereit();
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.c.snapshot().state);
  TEST_ASSERT_EQUAL_UINT8(1, r.c.snapshot().letzterGang);   // im Controller sichtbar ...
  TEST_ASSERT_EQUAL_UINT8(2, r.st.gang);                    // ... aber nicht gespeichert
  TEST_ASSERT_FALSE(r.st.hasEta); TEST_ASSERT_EQUAL(0, r.st.etaSaves); TEST_ASSERT_EQUAL(0, r.st.gangSaves);
  r.c.submit(Cmd::simple(CmdType::AUS, Source::TOUCH), r.now);
  TEST_ASSERT_EQUAL(0, r.st.saves);                         // Merker "ungelüftet" nicht gespeichert
  r.c.submit(Cmd::zeitAn(true, Source::TOUCH), r.now); r.c.tick(r.now += 100);
  TEST_ASSERT_TRUE(r.c.snapshot().zeitAn);                  // simulierter Zeitstart ist im Controller scharf ...
  TEST_ASSERT_EQUAL(0, r.st.zeitSaves);                     // ... aber nicht gespeichert
  r.c.ladeGespeichertes();                                  // zurück auf Bus: wieder wie gespeichert
  r.c.tick(r.now += 100);
  TEST_ASSERT_EQUAL_UINT8(2, r.c.snapshot().letzterGang);
  TEST_ASSERT_EQUAL_UINT16(0, r.c.etaModel().n[0]);
  TEST_ASSERT_FALSE(r.c.snapshot().ungeluefet);
  TEST_ASSERT_FALSE(r.c.snapshot().zeitAn);
}

void test_sim_lauf_ungesperrt_speichert_gegenprobe() {   // ohne Sperre wird gespeichert: der Test oben prüft also wirklich den Dekorator
  SimLauf r(false);
  r.heissBisBereit();
  TEST_ASSERT_EQUAL_UINT8(1, r.st.gang); TEST_ASSERT_TRUE(r.st.hasEta); TEST_ASSERT_EQUAL(1, r.st.etaSaves);
}

void setUp() {}
void tearDown() {}

static void test_reed_entprellt_und_unbekannt_bis_stabil() {
  ReedDebounce r;
  TEST_ASSERT_EQUAL((int)DoorValue::UNBEKANNT, (int)r.feed(true, 1000));    // erster Wert noch nicht stabil
  TEST_ASSERT_EQUAL((int)DoorValue::UNBEKANNT, (int)r.feed(true, 1050));
  TEST_ASSERT_EQUAL((int)DoorValue::ZU, (int)r.feed(true, 1100));           // 100 ms gleich: zu
  TEST_ASSERT_EQUAL((int)DoorValue::ZU, (int)r.feed(false, 1110));          // Flattern: bleibt zu
  TEST_ASSERT_EQUAL((int)DoorValue::ZU, (int)r.feed(true, 1150));
  TEST_ASSERT_EQUAL((int)DoorValue::ZU, (int)r.feed(false, 1160));
  TEST_ASSERT_EQUAL((int)DoorValue::ZU, (int)r.feed(false, 1255));
  TEST_ASSERT_EQUAL((int)DoorValue::OFFEN, (int)r.feed(false, 1260));       // 100 ms offen: offen
}


int main() {
  UNITY_BEGIN();
  RUN_TEST(test_reed_entprellt_und_unbekannt_bis_stabil);
  RUN_TEST(test_heiss_start_aufheizen_betriebsbereit);
  RUN_TEST(test_feucht_braucht_temperatur_und_feuchte);
  RUN_TEST(test_eta_erster_lauf_erst_gemessen_dann_gelernt);
  RUN_TEST(test_eta_zweiter_lauf_schaetzt_sofort);
  RUN_TEST(test_eta_feucht_nimmt_die_laengere_zeit);
  RUN_TEST(test_eta_lernt_nicht_bei_zielaenderung);
  RUN_TEST(test_eta_mittelwert_und_kleine_spruenge);
  RUN_TEST(test_modell_heiss_59_min_von_20_auf_90);
  RUN_TEST(test_modell_feucht_34_min_55_grad_75_prozent);
  RUN_TEST(test_modell_feucht_prognose_im_gemessenen_lauf);
  RUN_TEST(test_modell_feucht_warmstart_wenig_dampf_fehlt);
  RUN_TEST(test_modell_neustart_kurz_nach_dampf_ohne_siedezeit);
  RUN_TEST(test_modell_siedezeit_laeuft_und_endet_mit_der_messung);
  RUN_TEST(test_modell_anlauf_nicht_linear_und_feuchte_sinkt_beim_heizen);
  RUN_TEST(test_modell_aus_bis_aktiviert);
  RUN_TEST(test_modell_prognose_folgt_der_messung);
  RUN_TEST(test_modell_verdampfer_schaltbit_steuert_dampf);
  RUN_TEST(test_tuer_nur_beim_start);
  RUN_TEST(test_tuer_display_startet_immer_fernstart_nicht);
  RUN_TEST(test_door_input_frische);
  RUN_TEST(test_wasser_leer);
  RUN_TEST(test_ausschalten_wartet_dann_lueften_dann_aus);
  RUN_TEST(test_lueften_wartet_auf_ofen_aus);
  RUN_TEST(test_ueberspringen_abbrechen_manuell);
  RUN_TEST(test_neues_programm_in_wartet_behaelt_merker);
  RUN_TEST(test_programmzeit_abgelaufen_und_grenzen);
  RUN_TEST(test_summe_temperatur_feuchte_max_140);
  RUN_TEST(test_ui_regel_anderer_wert_wird_verringert);
  RUN_TEST(test_restzeit_und_ziele_im_betrieb);
  RUN_TEST(test_einzelziele_temperatur_und_feuchte);
  RUN_TEST(test_einzelziele_summengrenze_ohne_automatik);
  RUN_TEST(test_feucht_programm_feuchte_nicht_null);
  RUN_TEST(test_tuer_im_snapshot);
  RUN_TEST(test_busausfall_nur_anzeigen_und_weiterlaufen);
  RUN_TEST(test_merker_ueberlebt_neustart);
  RUN_TEST(test_zeitstart_startet_rueckgerechnet_vor_der_zielzeit);
  RUN_TEST(test_sync_vom_plant_in_snapshot_und_viewmodel);
  RUN_TEST(test_viewmodel_zeitstart_chip);
  RUN_TEST(test_zeitstart_feucht_und_manueller_start_loescht_flag);
  RUN_TEST(test_zeitstart_verfaellt_bei_offener_tuer_bus_und_wasser);
  RUN_TEST(test_zeitstart_im_zeitfenster_startet_sofort_auch_nach_neustart);
  RUN_TEST(test_zeitstart_ohne_uhrzeit_und_ungueltige_werte);
  RUN_TEST(test_zeitstart_verfaellt_wenn_die_sauna_schon_laeuft);
  RUN_TEST(test_zeitstart_bleibt_wenn_vorher_ausgeschaltet);
  RUN_TEST(test_zeitstart_legt_nach_bereit_das_naechste_programm_vor);
  RUN_TEST(test_leerlauf_abschaltung_niemand_oeffnet_die_tuer);
  RUN_TEST(test_leerlauf_keine_abschaltung_wenn_tuer_im_fenster_geoeffnet);
  RUN_TEST(test_leerlauf_tuer_in_den_ersten_10_minuten_zaehlt_nicht);
  RUN_TEST(test_leerlauf_ohne_tuersensor_keine_abschaltung);
  RUN_TEST(test_leerlauf_abschaltung_danach_lueften_wie_beim_ausschalten);
  RUN_TEST(test_laengste_dauer_4_stunden);
  RUN_TEST(test_untergrenzen_40_grad_20_prozent);
  RUN_TEST(test_neustart_im_nachlauf_zeigt_lueften);
  RUN_TEST(test_snapshot_seq_nur_bei_aenderung);
  RUN_TEST(test_format_hm);
  RUN_TEST(test_viewmodel);
  RUN_TEST(test_zeitueberlauf_programm_und_tuer);
  RUN_TEST(test_gang_und_eta_wartung);
  RUN_TEST(test_guard_laden_immer_zustand_gesperrt_einstellungen_durch);
  RUN_TEST(test_sim_lauf_gesperrt_veraendert_gespeichertes_nicht);
  RUN_TEST(test_sim_lauf_ungesperrt_speichert_gegenprobe);
  return UNITY_END();
}
