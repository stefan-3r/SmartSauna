// Native Tests ohne Lüfter und Licht (-DHAS_FAN=0 -DHAS_LIGHT=0, Env native_nooptions).
#include <string.h>
#include <unity.h>
#include "controller.h"
#include "ui_controller.h"
#include "sim_plant.h"

using namespace sauna;

struct Rig : ICmdSink {
  SimPlant plant;
  SimSensors door;
  MemStorage store;
  SaunaController ctl;
  UiController ui;
  uint32_t now = 1000;
  Rig() : ctl(plant, door, store), ui(*this, Config(), Source::TOUCH) { ctl.begin(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); }
  void submit(const Cmd& c) override { CmdResult r = ctl.submit(c, now); ui.onCmdResult(c.type, r, now); }
  void applyConfig(const Config& c) override { ctl.config() = c; }
  void run(uint32_t sek) { for (uint32_t i = 0; i < sek; i++) { plant.advance(1000); now += 1000; ctl.tick(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); } }
  void ev(UiEventType t, int idx = 0) { UiEvent e; e.type = t; e.index = idx; ui.onEvent(e, now); }
  const UiModel& m() { return ui.model(); }
  bool hat(UiId id) { for (int i = 0; i < m().itemCount; i++) if (m().items[i].id == id) return true; return false; }
};

static const Source T = Source::TOUCH;

void test_aus_geht_direkt_nach_aus() {
  Rig r; r.run(2);
  r.ev(UiEventType::HOME_HEISS); r.run(5);
  r.ev(UiEventType::HOME_AUS); r.run(1);
  TEST_ASSERT_TRUE(State::AUS == r.ctl.snapshot().state);
  TEST_ASSERT_FALSE(r.ctl.snapshot().ungeluefet);
  TEST_ASSERT_TRUE(PlantMode::AUS == r.plant.cmd.mode);
  TEST_ASSERT_FALSE(r.plant.cmd.luefter);
}

void test_lueften_und_licht_werden_abgelehnt() {
  Rig r; r.run(2);
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::simple(CmdType::JETZT_LUEFTEN, T), r.now));
  TEST_ASSERT_TRUE(CmdResult::WERT_UNZULAESSIG == r.ctl.submit(Cmd::licht(true, T), r.now));
  r.ev(UiEventType::HOME_HEISS); r.run(2);
  TEST_ASSERT_EQUAL(0, r.plant.cmd.lichtNr);
}

void test_menues_ohne_lueften_und_licht() {
  Rig r; r.run(2);
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_FALSE(r.hat(UiId::VENT_NOW));
  TEST_ASSERT_EQUAL(4, r.m().itemCount);
  r.ev(UiEventType::ITEM, 2);   // System rückt nach
  TEST_ASSERT_TRUE(UiScreen::SYSTEM_LISTE == r.m().screen);
  TEST_ASSERT_FALSE(r.hat(UiId::VENT_AFTER));
  TEST_ASSERT_FALSE(r.hat(UiId::AFTERHEAT));
  TEST_ASSERT_FALSE(r.hat(UiId::LIGHT_AFTER));
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_aus_geht_direkt_nach_aus);
  RUN_TEST(test_lueften_und_licht_werden_abgelehnt);
  RUN_TEST(test_menues_ohne_lueften_und_licht);
  return UNITY_END();
}
