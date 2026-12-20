// Native Tests für Öfen ohne Verdampfer (-DHAS_STEAMER=0, Env native_nosteam): keine Feuchte in Befehlen, Menüs und Anzeige.
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include "controller.h"
#include "ui_controller.h"
#include "../../lib/sauna_ui/ui_json.h"
#include "sim_plant.h"
#include "viewmodel.h"

using namespace sauna;

struct Rig : ICmdSink {
  SimPlant plant;
  SimSensors door;
  MemStorage store;
  SaunaController ctl;
  UiController ui;
  uint32_t now = 1000;
  Cmd last;
  Rig() : ctl(plant, door, store), ui(*this, Config(), Source::TOUCH) { ctl.begin(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); }
  void submit(const Cmd& c) override { last = c; CmdResult r = ctl.submit(c, now); ui.onCmdResult(c.type, r, now); }
  void applyConfig(const Config& c) override { ctl.config() = c; }
  void run(uint32_t sek) { for (uint32_t i = 0; i < sek; i++) { plant.advance(1000); now += 1000; ctl.tick(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); } }
  void ev(UiEventType t, int idx = 0) { UiEvent e; e.type = t; e.index = idx; ui.onEvent(e, now); }
  const UiModel& m() { return ui.model(); }
};

static const Source T = Source::TOUCH;

void test_feucht_und_feuchtwerte_werden_abgelehnt() {
  Rig r; r.run(2);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::start(Program::FEUCHT, T), r.now));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::startFrei(80, 40, 60, T), r.now));
  TEST_ASSERT_TRUE(State::AUS == r.ctl.snapshot().state);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::zeitProg(Program::FEUCHT, T), r.now));
  TEST_ASSERT_TRUE(CmdResult::OK == r.ctl.submit(Cmd::startFrei(80, 0, 60, T), r.now));   // nur Ofen geht
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::feuchte(50, T), r.now));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.plant.cmd.hSoll);
}

void test_heiss_startet_und_hat_keine_feuchtekarte() {
  Rig r;
  r.ev(UiEventType::HOME_HEISS); r.run(2);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.ctl.snapshot().state);
  TEST_ASSERT_FALSE(r.m().home.zeigeFeuchte);
  TEST_ASSERT_EQUAL(0, r.m().empfohlen);
}

void test_empfohlen_bleibt_null_auch_nach_gang() {
  Rig r;
  r.run(2);
  TEST_ASSERT_EQUAL(0, r.m().empfohlen);
}

void test_programmwahl_hat_standard_und_frei_ohne_feuchte() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0);   // Menü -> Programm
  TEST_ASSERT_TRUE(UiScreen::PROGRAMM_WAHL == r.m().screen);
  TEST_ASSERT_EQUAL(2, r.m().itemCount);
  TEST_ASSERT_EQUAL_STRING("Standard", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("Frei starten", r.m().items[1].label);
  r.ev(UiEventType::ITEM, 1);   // Frei starten: Temperatur und Laufzeit, keine Feuchte
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  TEST_ASSERT_EQUAL(2, r.m().itemCount);
  TEST_ASSERT_EQUAL_STRING("Temperatur", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("Laufzeit", r.m().items[1].label);
}

void test_zeitstart_ohne_programmzeile_und_zeilen_rutschen() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 1);   // Menü -> Zeitstart
  TEST_ASSERT_TRUE(UiScreen::ZEITSTART == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Aktiv", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("Fertig um", r.m().items[1].label);
  r.ev(UiEventType::ITEM, 1);   // Fertig um öffnet den Uhrzeit-Dialog
  TEST_ASSERT_TRUE(UiScreen::ZEIT_DIALOG == r.m().screen);
}

void test_json_meldet_ohne_verdampfer() {
  Rig r;
  static char buf[8192];
  JsonWriter w(nullptr, nullptr, buf, sizeof buf, true);
  w.begin(); uiFields(w, r.m(), "bus-live", true, false); w.end();
  buf[w.size()] = 0;
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"steam\":false"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_feucht_und_feuchtwerte_werden_abgelehnt);
  RUN_TEST(test_heiss_startet_und_hat_keine_feuchtekarte);
  RUN_TEST(test_empfohlen_bleibt_null_auch_nach_gang);
  RUN_TEST(test_programmwahl_hat_standard_und_frei_ohne_feuchte);
  RUN_TEST(test_zeitstart_ohne_programmzeile_und_zeilen_rutschen);
  RUN_TEST(test_json_meldet_ohne_verdampfer);
  return UNITY_END();
}
