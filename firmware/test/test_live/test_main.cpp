// Native Tests für LiveSession (Schreibmodus, lib/sauna_griffin/live_session.*): Freigabe nur bei ruhigem Bus, sofortiges Ende bei fremdem Sender,
// Sendefehler und Handschalter, Wiederanmeldung nur nach Verbindungsverlust mit Autostart (ruht dann bis zum geänderten Soll).
// Läuft im Env native_tx (SAUNA_TX_BUILD_ALLOWED=1), damit TxGate an die Bus-Attrappe sendet.
#include <unity.h>
#include <string.h>
#include <vector>
#include "live_session.h"
#include "true_frame.h"
#include "values.h"

using namespace sauna;

struct FakeBus : IBusPort {
  std::vector<std::vector<uint8_t>> frames;
  bool fail = false;
  int lead = -1, post = -1;
  void begin() override {}
  bool poll(Telegram&) override { return false; }
  uint32_t frameErrors() const override { return 0; }
  uint32_t baud() const override { return 7840; }
  void setBaud(uint32_t) override {}
  void setInvert(bool) override {}
  void setTxTiming(int l, int p, int) override { lead = l; post = p; }
 private:
  bool write(const uint8_t* d, size_t n) override { if (fail) return false; frames.emplace_back(d, d + n); return true; }
};

// Lauf wie im UART-Empfang: eigener Rahmen, Vorspann der LE, Antwort (Code + Daten)
static Telegram antwort(const std::vector<uint8_t>& f, const uint8_t* ans, size_t am) {
  uint8_t d[96]; size_t n = f.size(); memcpy(d, f.data(), n);
  if (ans && am) {
    const uint8_t v[5] = {0xCC, 0xCC, 0xCC, 0xCC, 0xF0}; memcpy(d + n, v, 5); n += 5;
    size_t k = tf::build(ans, am, d + n, sizeof d - n);
    d[n + 1] = tf::LE; d[n + 3] = 0x07; d[n + 4] = 0x0A;
    uint16_t crc = tf::crcXmodem(d + n + 1, k - 3); d[n + k - 2] = crc >> 8; d[n + k - 1] = crc & 0xFF;
    n += k;
  }
  Telegram t; parseRun(d, nullptr, n, t); t.own = true;
  return t;
}

static Telegram fremd() {   // Abfrage 64 eines Bedienteils, ohne Antwort
  const uint8_t p[1] = {code::Q_STATUS}; uint8_t d[16]; size_t n = tf::build(p, 1, d, sizeof d);
  Telegram t; parseRun(d, nullptr, n, t); t.own = false;
  return t;
}

static const char* letzteZeile = "";
static char zeile[200];
static void logFn(const char* s) { strncpy(zeile, s, sizeof zeile - 1); letzteZeile = zeile; }

struct Rig {   // Takt 1 ms; LE antwortet auf jeden Rahmen, Schaltbyte nach Ofen/Verdampfer/Lüfter
  FakeBus bus;
  TxGate gate;
  LiveSession s;
  int64_t us = 100000000;
  uint32_t ms = 100000;
  bool answers = true, foreign = false;
  uint8_t sw = 0;
  size_t seen = 0;
  int64_t nextForeignUs = 0;
  static DriverConfig dcfg() { DriverConfig c; c.quietUs = 1000000; return c; }
  static LiveConfig lcfg(bool autostart) { LiveConfig c; c.autostart = autostart; return c; }
  explicit Rig(bool autostart = false) : s(bus, gate, lcfg(autostart), dcfg()) { s.setLog(logFn); }
  void step() {
    us += 1000; ms += 1;
    if (foreign && us >= nextForeignUs) { nextForeignUs = us + 500000; s.onTelegram(fremd(), PlantValues(), us, ms); }
    s.tick(us, ms);
    while (seen < bus.frames.size()) {
      const std::vector<uint8_t>& f = bus.frames[seen++];
      uint8_t c = f[tf::HEAD];
      if (c == code::OFEN) sw = f[tf::HEAD + 1] ? (uint8_t)(sw | 0x10) : (uint8_t)(sw & ~0x10);
      if (c == code::VERDAMPFER) sw = f[tf::HEAD + 1] ? (uint8_t)(sw | 0x20) : (uint8_t)(sw & ~0x20);
      if (c == code::LUEFTER) sw = f[tf::HEAD + 1] ? (uint8_t)(sw | 0x04) : (uint8_t)(sw & ~0x04);
      if (!answers) { s.onTelegram(antwort(f, nullptr, 0), PlantValues(), us, ms); continue; }
      uint8_t a[8] = {c}; size_t am = 1; PlantValues v;
      if (c == code::Q_STATUS) { a[1] = sw; a[2] = 0; a[3] = 0; a[4] = a[5] = a[6] = 0; am = 7;
        v.statusByte.v = sw; v.statusByte.ms = ms; v.wasserByte.v = 0; v.wasserByte.ms = ms; v.tIst.v = 30; v.tIst.ms = ms; }
      s.onTelegram(antwort(f, a, am), v, us, ms);
    }
  }
  void run(double sek) { for (int64_t i = 0; i < (int64_t)(sek * 1000); i++) step(); }
  int count(uint8_t c) const { int n = 0; for (auto& f : bus.frames) n += f[tf::HEAD] == c; return n; }
};

static PlantCommand heizen(float t) { PlantCommand c; c.mode = PlantMode::HEIZEN; c.tSoll = t; c.hSoll = 0; c.dauerMin = 60; return c; }

void test_ohne_anforderung_nie_senden() {
  Rig r; r.run(20);
  TEST_ASSERT_EQUAL(0, (int)r.bus.frames.size());
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());
  TEST_ASSERT_FALSE(r.gate.unlocked());
}

void test_wartet_auf_ruhigen_bus_dann_anmeldung() {
  Rig r; r.foreign = true;
  r.s.request(true, r.us);
  TEST_ASSERT_TRUE(LiveSession::WARTET == r.s.phase());
  r.run(10);
  TEST_ASSERT_TRUE(LiveSession::WARTET == r.s.phase());      // Bedienteil sendet: keine Freigabe
  TEST_ASSERT_TRUE(ArmResult::BEDIENTEIL_AKTIV == r.s.lastArm());
  TEST_ASSERT_EQUAL(0, (int)r.bus.frames.size());
  TEST_ASSERT_FALSE(r.gate.unlocked());
  r.foreign = false; r.run(3);
  TEST_ASSERT_TRUE(LiveSession::AKTIV == r.s.phase());
  TEST_ASSERT_TRUE(r.gate.unlocked());
  TEST_ASSERT_TRUE(r.gate.abgezogen());
  TEST_ASSERT_TRUE(r.bus.frames.size() >= 1);
  TEST_ASSERT_EQUAL_HEX8(code::ANMELDUNG, r.bus.frames[0][tf::HEAD]);
  TEST_ASSERT_EQUAL(150, r.bus.lead);
  TEST_ASSERT_EQUAL(150, r.bus.post);
  r.run(10);
  TEST_ASSERT_TRUE(r.s.sessionOk());
  TEST_ASSERT_EQUAL_UINT32(r.s.sent(), r.s.answered());
}

void test_fremder_sender_beendet_sofort_auch_mit_autostart() {
  Rig r(true); r.s.request(true, r.us); r.run(10);
  TEST_ASSERT_TRUE(LiveSession::AKTIV == r.s.phase());
  r.s.onTelegram(fremd(), PlantValues(), r.us, r.ms);
  size_t n = r.bus.frames.size();
  r.step();
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());
  TEST_ASSERT_TRUE(LinkStop::FREMDER_SENDER == r.s.lastStop());
  TEST_ASSERT_FALSE(r.gate.unlocked());
  TEST_ASSERT_FALSE(r.gate.abgezogen());
  TEST_ASSERT_FALSE(r.s.retryPending());                   // keine Wiederanmeldung nach fremdem Sender
  r.run(60);
  TEST_ASSERT_EQUAL((int)n, (int)r.bus.frames.size());
}

void test_handschalter_aus_wirkt_sofort() {
  Rig r(true); r.s.request(true, r.us); r.run(10);
  r.s.request(false, r.us);
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());
  TEST_ASSERT_FALSE(r.gate.unlocked());
  TEST_ASSERT_FALSE(r.s.retryPending());
  size_t n = r.bus.frames.size(); r.run(60);
  TEST_ASSERT_EQUAL((int)n, (int)r.bus.frames.size());
}

void test_sendefehler_beendet_ohne_wiederanmeldung() {
  Rig r(true); r.s.request(true, r.us); r.run(10);
  r.bus.fail = true; r.run(2);
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());
  TEST_ASSERT_TRUE(LinkStop::SENDEFEHLER == r.s.lastStop());
  TEST_ASSERT_FALSE(r.gate.unlocked());
  TEST_ASSERT_FALSE(r.s.retryPending());
}

void test_verbindung_verloren_ohne_autostart_bleibt_aus() {
  Rig r(false); r.s.request(true, r.us); r.run(10);
  r.answers = false; r.run(200);
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());
  TEST_ASSERT_TRUE(LinkStop::VERLOREN == r.s.lastStop());
  TEST_ASSERT_FALSE(r.s.retryPending());
  TEST_ASSERT_FALSE(r.gate.unlocked());
}

void test_verbindung_verloren_autostart_meldet_nach_30s_an_und_ruht() {
  Rig r(true);
  r.s.setDesired(heizen(80), r.ms);
  r.s.request(true, r.us); r.run(30);
  TEST_ASSERT_TRUE(r.count(code::OFEN) >= 1);              // erster Start: Soll gilt sofort
  r.answers = false;
  int i = 0; while (r.s.phase() != LiveSession::AUS && i++ < 300000) r.step();
  TEST_ASSERT_TRUE(LinkStop::VERLOREN == r.s.lastStop());
  TEST_ASSERT_TRUE(r.s.retryPending());
  TEST_ASSERT_FALSE(r.gate.unlocked());
  r.sw = 0;                                                // LE wurde in der Zeit ausgeschaltet
  r.answers = true;
  r.run(29);
  TEST_ASSERT_TRUE(LiveSession::AUS == r.s.phase());       // vor Ablauf der 30 s nichts
  r.run(5);
  TEST_ASSERT_TRUE(LiveSession::AKTIV == r.s.phase());
  TEST_ASSERT_TRUE(r.s.driver().idle());                   // ruht: der Planer schaltet den Ofen nicht von selbst wieder ein
  int ofen = r.count(code::OFEN); r.run(60);
  TEST_ASSERT_EQUAL(ofen, r.count(code::OFEN));
  r.s.setDesired(heizen(70), r.ms); r.run(30);              // erst ein geändertes Soll weckt die Sitzung
  TEST_ASSERT_EQUAL(ofen + 1, r.count(code::OFEN));
}

void test_status_texte() {
  TEST_ASSERT_EQUAL_STRING("aktiv", LiveSession::phaseText(LiveSession::AKTIV));
  TEST_ASSERT_EQUAL_STRING("Bedienteil aktiv", LiveSession::armText(ArmResult::BEDIENTEIL_AKTIV));
  TEST_ASSERT_EQUAL_STRING("Sitzung verloren (LE antwortet nicht)", LiveSession::stopText(LinkStop::VERLOREN));
  Rig r; r.s.request(true, r.us);
  TEST_ASSERT_EQUAL_STRING("live: Schreibmodus angefordert, warte auf ruhigen Bus (1 s ohne Bedienteil)", letzteZeile);
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ohne_anforderung_nie_senden);
  RUN_TEST(test_wartet_auf_ruhigen_bus_dann_anmeldung);
  RUN_TEST(test_fremder_sender_beendet_sofort_auch_mit_autostart);
  RUN_TEST(test_handschalter_aus_wirkt_sofort);
  RUN_TEST(test_sendefehler_beendet_ohne_wiederanmeldung);
  RUN_TEST(test_verbindung_verloren_ohne_autostart_bleibt_aus);
  RUN_TEST(test_verbindung_verloren_autostart_meldet_nach_30s_an_und_ruht);
  RUN_TEST(test_status_texte);
  return UNITY_END();
}
