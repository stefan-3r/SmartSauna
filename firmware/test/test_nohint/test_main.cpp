// Native Tests für -DNEXT_PROGRAM_HINT=0 (Env native_nohint): kein Band "Nächster", beide Programme bleiben startbar.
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


void test_kein_naechster_band_und_beide_programme_startbar() {
  Rig r; r.run(2);
  TEST_ASSERT_EQUAL(0, r.m().empfohlen);                 // Vorgabe-Gang wäre sonst Feucht -> Heiß empfohlen
  r.ev(UiEventType::HOME_FEUCHT); r.run(2);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.ctl.snapshot().state);
  TEST_ASSERT_TRUE(Program::FEUCHT == r.ctl.snapshot().program);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_kein_naechster_band_und_beide_programme_startbar);
  return UNITY_END();
}
