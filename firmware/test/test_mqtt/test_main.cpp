// Native Tests: MQTT-Codec (Topics, Befehle, Zustands-Publisher).
#include <string.h>
#include <unity.h>
#include "mqtt_codec.h"

using namespace sauna;

static ParseResult parse(const char* topic, const char* payload, Cmd& c) {
  return parseCommand("sauna", topic, payload, strlen(payload), c);
}

void test_start_hot_humid_custom() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/start_hot", "true", c));
  TEST_ASSERT_TRUE(CmdType::START == c.type && Program::HEISS == c.program && Source::MQTT == c.source);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/start_humid", " 1 ", c));
  TEST_ASSERT_TRUE(Program::FEUCHT == c.program);
  TEST_ASSERT_TRUE(ParseResult::IGNORIERT == parse("sauna/cmd/start_hot", "false", c));   // Rücksetzen der Taste löst nichts aus
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/start_custom", "{\"temperature\":60,\"humidity\":40,\"minutes\":90}", c));
  TEST_ASSERT_TRUE(Program::FREI == c.program);
  TEST_ASSERT_EQUAL_FLOAT(60.0f, c.tSoll); TEST_ASSERT_EQUAL_FLOAT(40.0f, c.hSoll); TEST_ASSERT_EQUAL_UINT32(90, c.minuten);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/start_custom", " { \"minutes\" : 60 , \"humidity\":0, \"temperature\": 85.5 } ", c));   // Reihenfolge und Leerraum frei
  TEST_ASSERT_EQUAL_FLOAT(0.0f, c.hSoll); TEST_ASSERT_EQUAL_FLOAT(85.5f, c.tSoll);
}

void test_ungueltige_custom_payloads() {
  Cmd c;
  const char* bad[] = {"", "heiss", "frei 60 70 90", "{}", "{\"temperature\":60,\"humidity\":40}", "{\"temperature\":60,\"humidity\":40,\"minutes\":30,\"x\":1}",
                       "{\"temperature\":60,\"temperature\":61,\"humidity\":40,\"minutes\":30}", "{\"temperature\":60,\"humidity\":40,\"minutes\":30} x",
                       "{\"temperature\":60,\"humidity\":40,\"minutes\":-5}", "{\"temperature\":60,\"humidity\":40,\"minutes\":1.5}",
                       "{\"temperature\":\"60\",\"humidity\":40,\"minutes\":30}", "{\"temperature\":nan,\"humidity\":40,\"minutes\":30}",
                       "{\"temperature\":60,\"humidity\":40,\"minutes\":30", "{\"temperature\":60 \"humidity\":40,\"minutes\":30}"};
  for (const char* b : bad) TEST_ASSERT_TRUE_MESSAGE(ParseResult::UNGUELTIG == parse("sauna/cmd/start_custom", b, c), b);
}

void test_ausloeser() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/stop", "true", c));
  TEST_ASSERT_TRUE(CmdType::AUS == c.type);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/ventilate_now", "1", c));
  TEST_ASSERT_TRUE(CmdType::JETZT_LUEFTEN == c.type);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/skip_ventilation", "ON", c));
  TEST_ASSERT_TRUE(CmdType::UEBERSPRINGEN == c.type);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/cancel_ventilation", "true", c));
  TEST_ASSERT_TRUE(CmdType::LUEFTEN_ABBRECHEN == c.type);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/water_refilled", "true", c));
  TEST_ASSERT_TRUE(CmdType::WASSER_GEFUELLT == c.type);
  TEST_ASSERT_TRUE(ParseResult::IGNORIERT == parse("sauna/cmd/stop", "false", c));
  TEST_ASSERT_TRUE(ParseResult::IGNORIERT == parse("sauna/cmd/stop", "0", c));
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/stop", "vielleicht", c));
}

void test_restzeit_und_einzelziele() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/set_remaining_minutes", "45", c));
  TEST_ASSERT_TRUE(CmdType::SET_RESTZEIT == c.type);
  TEST_ASSERT_EQUAL_UINT32(45, c.minuten);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/set_remaining_minutes", "-3", c));
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/set_remaining_minutes", "45 min", c));
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/set_temperature", "70", c));
  TEST_ASSERT_TRUE(CmdType::SET_TEMPERATUR == c.type);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, c.tSoll);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/set_humidity", "40", c));
  TEST_ASSERT_TRUE(CmdType::SET_FEUCHTE == c.type);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, c.hSoll);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/set_temperature", "70 40", c));
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/set_humidity", "nan", c));
}

void test_unbekannte_und_fremde_topics() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("sauna/cmd/reboot", "1", c));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("sauna/cmd/start", "heiss", c));   // alte Namen sind weg
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("sauna/cmd/aus", "1", c));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("sauna/status/state", "1", c));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("andere/cmd/stop", "1", c));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("saunax/cmd/stop", "1", c));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parse("sauna/cmd/", "1", c));
  char lang[200]; memset(lang, 'a', sizeof lang - 1); lang[sizeof lang - 1] = 0;
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/start_custom", lang, c));   // zu lang
}

void test_door_input() {
  DoorValue v = DoorValue::UNBEKANNT;
  TEST_ASSERT_TRUE(ParseResult::OK == parseDoorInput("sauna", "sauna/in/door", "closed", 6, v)); TEST_ASSERT_TRUE(DoorValue::ZU == v);
  TEST_ASSERT_TRUE(ParseResult::OK == parseDoorInput("sauna", "sauna/in/door", " OPEN\n", 6, v)); TEST_ASSERT_TRUE(DoorValue::OFFEN == v);
  TEST_ASSERT_TRUE(ParseResult::OK == parseDoorInput("sauna", "sauna/in/door", "unknown", 7, v)); TEST_ASSERT_TRUE(DoorValue::UNBEKANNT == v);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parseDoorInput("sauna", "sauna/in/door", "true", 4, v));
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parseDoorInput("sauna", "sauna/in/door", "", 0, v));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parseDoorInput("sauna", "sauna/in/other", "open", 4, v));
  TEST_ASSERT_TRUE(ParseResult::UNBEKANNT == parseDoorInput("sauna", "sauna/cmd/in/door", "open", 4, v));
  MqttMsg m;
  buildResult("sauna", CmdType::START, CmdResult::TUER_UNBEKANNT, m);
  TEST_ASSERT_EQUAL_STRING("START:DOOR_UNKNOWN", m.payload);
}

void test_result_und_fehlermeldungen() {
  MqttMsg m;
  buildResult("sauna", CmdType::START, CmdResult::TUER_OFFEN, m);
  TEST_ASSERT_EQUAL_STRING("sauna/result", m.topic);
  TEST_ASSERT_EQUAL_STRING("START:DOOR_OPEN", m.payload);
  TEST_ASSERT_FALSE(m.retain);
  buildResult("sauna", CmdType::SET_TEMPERATUR, CmdResult::WERT_UNZULAESSIG, m);
  TEST_ASSERT_EQUAL_STRING("SET_TEMPERATURE:VALUE_INVALID", m.payload);
  buildResult("sauna", CmdType::AUS, CmdResult::FALSCHER_ZUSTAND, m);
  TEST_ASSERT_EQUAL_STRING("STOP:WRONG_STATE", m.payload);
  buildParseError("sauna", "sauna/cmd/xyz\n\"boese\"", ParseResult::UNBEKANNT, m);
  TEST_ASSERT_EQUAL_STRING("/cmd/xyz??boese?:UNKNOWN", m.payload);   // Steuerzeichen bereinigt
  buildOnline("sauna", true, m);
  TEST_ASSERT_EQUAL_STRING("sauna/online", m.topic);
  TEST_ASSERT_EQUAL_STRING("online", m.payload);
  TEST_ASSERT_TRUE(m.retain);
}

static const MqttSysInfo SYS{"192.0.2.57", "403c54d", 0xFFFFFFFFu, 41.5f, false, "TASK_WDT", 90000, 40000, 1800};

static const MqttMsg* find(const MqttMsg* m, size_t n, const char* topic) {
  for (size_t i = 0; i < n; i++) if (!strcmp(m[i].topic, topic)) return &m[i];
  return nullptr;
}

void test_publisher_voll_dann_nur_aenderungen_und_drosselung() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  s.tIst = 25.84f; s.hIst = 41.0f;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "bus-observation", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL(StatePublisher::FIELDS, n);   // erster Lauf: alles
  const MqttMsg* x = find(m, n, "sauna/climate/temperature_actual");
  TEST_ASSERT_NOT_NULL(x);
  TEST_ASSERT_EQUAL_STRING("25.8", x->payload);
  TEST_ASSERT_TRUE(x->retain);
  TEST_ASSERT_EQUAL_STRING("OFF", find(m, n, "sauna/status/state")->payload);
  TEST_ASSERT_EQUAL_STRING("NONE", find(m, n, "sauna/status/program")->payload);
  TEST_ASSERT_EQUAL_STRING("NONE", find(m, n, "sauna/timer/kind")->payload);
  TEST_ASSERT_EQUAL_STRING("--", find(m, n, "sauna/timer/remaining_time")->payload);   // nicht leer: ioBroker macht daraus "NaN"
  TEST_ASSERT_EQUAL_STRING("0", find(m, n, "sauna/timer/remaining_seconds")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/status/ventilation_pending")->payload);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/safety/bus_ok")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/safety/water_empty")->payload);
  TEST_ASSERT_EQUAL_STRING("null", find(m, n, "sauna/safety/door_open")->payload);   // kein Türsensor
  TEST_ASSERT_EQUAL_STRING("192.0.2.57", find(m, n, "sauna/system/ip_address")->payload);
  TEST_ASSERT_EQUAL_STRING("403c54d", find(m, n, "sauna/system/firmware_version")->payload);
  TEST_ASSERT_TRUE(find(m, n, "sauna/system/ip_address")->retain);
  TEST_ASSERT_EQUAL(0, p.update(s, "bus-observation", SYS, 2000, m, StatePublisher::FIELDS));   // nichts geändert

  s.tIst = 26.3f; s.state = State::AUFHEIZEN; s.program = Program::FREI; s.restSek = 10800;
  n = p.update(s, "bus-observation", SYS, 3000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("HEATING_UP", find(m, n, "sauna/status/state")->payload);   // Zustand sofort
  TEST_ASSERT_EQUAL_STRING("CUSTOM", find(m, n, "sauna/status/program")->payload);
  TEST_ASSERT_EQUAL_STRING("RUNTIME", find(m, n, "sauna/timer/kind")->payload);
  TEST_ASSERT_NULL(find(m, n, "sauna/climate/temperature_actual"));   // Ist-Wert gedrosselt (10 s)
  TEST_ASSERT_NULL(find(m, n, "sauna/timer/remaining_seconds"));
  n = p.update(s, "bus-observation", SYS, 11001, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("26.3", find(m, n, "sauna/climate/temperature_actual")->payload);
  TEST_ASSERT_EQUAL_STRING("3:00", find(m, n, "sauna/timer/remaining_time")->payload);
  TEST_ASSERT_EQUAL_STRING("10800", find(m, n, "sauna/timer/remaining_seconds")->payload);

  float hGueltig = s.hIst;
  s.hIst = NAN;   // ungültiger Wert -> nichts senden (kein "null": ioBroker-Datenpunkt bliebe sonst nicht number)
  n = p.update(s, "bus-observation", SYS, 30000, m, StatePublisher::FIELDS);
  TEST_ASSERT_NULL(find(m, n, "sauna/climate/humidity_actual"));
  s.hIst = hGueltig;

  p.reset();      // nach Wiederverbindung wieder alles
  TEST_ASSERT_EQUAL(StatePublisher::FIELDS, p.update(s, "bus-observation", SYS, 31000, m, StatePublisher::FIELDS));
}

void test_publisher_sicherheit_und_wartezustand() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  s.tuerSensor = true; s.tuerBekannt = true; s.tuerOffen = true; s.fehler = ERR_BUS | ERR_WASSER;
  s.state = State::WARTET_AUF_LUEFTUNG; s.ungeluefet = true; s.restSek = 600;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "sim", SYS, 0, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/safety/door_open")->payload);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/safety/water_empty")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/safety/bus_ok")->payload);
  TEST_ASSERT_EQUAL_STRING("WAITING_FOR_VENTILATION", find(m, n, "sauna/status/state")->payload);
  TEST_ASSERT_EQUAL_STRING("WAIT_TIMER", find(m, n, "sauna/timer/kind")->payload);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/status/ventilation_pending")->payload);
  s.tuerBekannt = false;   // Sensor da, Zustand unbekannt: null statt eines alten Werts
  n = p.update(s, "sim", SYS, 50, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("null", find(m, n, "sauna/safety/door_open")->payload);
  s.state = State::LUEFTEN_NACHHEIZEN;
  n = p.update(s, "sim", SYS, 100, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("VENTILATING_REHEATING", find(m, n, "sauna/status/state")->payload);
  TEST_ASSERT_EQUAL_STRING("VENTILATION", find(m, n, "sauna/timer/kind")->payload);
}

void test_publisher_ip_aenderung_und_ohne_wlan() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  MqttMsg m[StatePublisher::FIELDS];
  p.update(s, "sim", SYS, 0, m, StatePublisher::FIELDS);
  MqttSysInfo neu{"192.0.2.99", "403c54d"};
  size_t n = p.update(s, "sim", neu, 100, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL(1, n);
  TEST_ASSERT_EQUAL_STRING("192.0.2.99", find(m, n, "sauna/system/ip_address")->payload);
  MqttSysInfo ohne{"", "403c54d"};   // WLAN weg: nichts senden, die letzte IP bleibt am Broker stehen
  TEST_ASSERT_EQUAL(0, p.update(s, "sim", ohne, 200, m, StatePublisher::FIELDS));
}

void test_publisher_sync() {
  StatePublisher p("sauna");
  SaunaSnapshot s; s.sync = SyncState::AUSSTEHEND;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "bus-live", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("PENDING", find(m, n, "sauna/status/sync")->payload);
  s.sync = SyncState::OK; n = p.update(s, "bus-live", SYS, 2000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("OK", find(m, n, "sauna/status/sync")->payload);
  s.sync = SyncState::GESTOERT; n = p.update(s, "bus-live", SYS, 3000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("FAULT", find(m, n, "sauna/status/sync")->payload);
}

void test_publisher_bereit_um_nur_mit_modell_und_uhrzeit() {
  StatePublisher p("sauna");
  SaunaSnapshot s; s.state = State::AUFHEIZEN; s.etaSek = 1380; s.etaModell = false;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "bus-observation", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("--", find(m, n, "sauna/status/ready_at")->payload);   // ohne aktives Modell keine Prognose
  TEST_ASSERT_EQUAL_STRING("0", find(m, n, "sauna/timer/eta_minutes")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/status/eta_model")->payload);
  s.etaModell = true; s.modellAktiv = true;
  MqttSysInfo uhr{"192.0.2.57", "403c54d", 17 * 3600 + 50 * 60};   // 17:50
  n = p.update(s, "bus-observation", uhr, 100000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("23", find(m, n, "sauna/timer/eta_minutes")->payload);
  TEST_ASSERT_EQUAL_STRING("18:13", find(m, n, "sauna/status/ready_at")->payload);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/status/eta_model")->payload);
  s.state = State::BETRIEBSBEREIT;   // nur beim Aufheizen
  n = p.update(s, "bus-observation", uhr, 200000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("--", find(m, n, "sauna/status/ready_at")->payload);
  MqttSysInfo ohne{"192.0.2.57", "403c54d"};   // Uhrzeit unbekannt
  s.state = State::AUFHEIZEN;
  n = p.update(s, "bus-observation", ohne, 300000, m, StatePublisher::FIELDS);
  TEST_ASSERT_NULL(find(m, n, "sauna/status/ready_at"));   // bleibt "--": keine neue Nachricht
}

void test_zeitstart_befehle_und_status() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/schedule_enabled", "true", c));
  TEST_ASSERT_TRUE(CmdType::ZEIT_AN == c.type && c.minuten == 1);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/schedule_time", "06:35", c));
  TEST_ASSERT_TRUE(CmdType::ZEIT_UHR == c.type && c.minuten == 6 * 60 + 35);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/schedule_time", "24:00", c));
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/schedule_time", "6:35", c));
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/schedule_program", "humid", c));
  TEST_ASSERT_TRUE(CmdType::ZEIT_PROG == c.type && Program::FEUCHT == c.program);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/schedule_program", "CUSTOM", c));
  StatePublisher p("sauna");
  SaunaSnapshot s; s.zeitAn = true; s.zeitMin = 6 * 60 + 35; s.zeitProg = 2; s.zeitStartMin = 5 * 60 + 40;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "bus-observation", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/schedule/enabled")->payload);
  TEST_ASSERT_EQUAL_STRING("06:35", find(m, n, "sauna/schedule/time")->payload);
  TEST_ASSERT_EQUAL_STRING("HUMID", find(m, n, "sauna/schedule/program")->payload);
  TEST_ASSERT_EQUAL_STRING("05:40", find(m, n, "sauna/schedule/start_at")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/schedule/auto_started")->payload);
  s.zeitAuto = true; s.zeitErg = ZE_GESTARTET; s.zeitAn = false;
  n = p.update(s, "bus-observation", SYS, 2000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/schedule/auto_started")->payload);
  TEST_ASSERT_EQUAL_STRING("STARTED", find(m, n, "sauna/schedule/result")->payload);
}

void test_befehl_eta_model() {
  Cmd c;
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/eta_model", "true", c));
  TEST_ASSERT_TRUE(CmdType::SET_MODELL == c.type && c.minuten == 1);
  TEST_ASSERT_TRUE(ParseResult::OK == parse("sauna/cmd/eta_model", "false", c));
  TEST_ASSERT_TRUE(CmdType::SET_MODELL == c.type && c.minuten == 0);
  TEST_ASSERT_TRUE(ParseResult::UNGUELTIG == parse("sauna/cmd/eta_model", "vielleicht", c));
}

void test_publisher_chiptemperatur_und_flag() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "sim", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("41.5", find(m, n, "sauna/system/chip_temperature")->payload);
  TEST_ASSERT_EQUAL_STRING("false", find(m, n, "sauna/system/chip_overheat")->payload);
  MqttSysInfo hot = SYS; hot.chipTemp = 72.0f; hot.chipOverheat = true;
  n = p.update(s, "sim", hot, 2000, m, StatePublisher::FIELDS);   // Temperatur gedrosselt (30 s), Flag sofort
  TEST_ASSERT_NULL(find(m, n, "sauna/system/chip_temperature"));
  TEST_ASSERT_EQUAL_STRING("true", find(m, n, "sauna/system/chip_overheat")->payload);
  n = p.update(s, "sim", hot, 31001, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("72.0", find(m, n, "sauna/system/chip_temperature")->payload);
  MqttSysInfo none{"192.0.2.57", "403c54d"};   // ohne Messung: nichts senden
  StatePublisher q("sauna");
  n = q.update(s, "sim", none, 0, m, StatePublisher::FIELDS);
  TEST_ASSERT_NULL(find(m, n, "sauna/system/chip_temperature"));
  TEST_ASSERT_NULL(find(m, n, "sauna/system/chip_overheat"));
}

void test_publisher_betriebswerte() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  MqttMsg m[StatePublisher::FIELDS];
  size_t n = p.update(s, "sim", SYS, 1000, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("TASK_WDT", find(m, n, "sauna/system/reset_reason")->payload);
  TEST_ASSERT_EQUAL_STRING("90000", find(m, n, "sauna/system/heap_min")->payload);
  TEST_ASSERT_EQUAL_STRING("40000", find(m, n, "sauna/system/heap_block_min")->payload);
  TEST_ASSERT_EQUAL_STRING("1800", find(m, n, "sauna/system/stack_min")->payload);
  MqttSysInfo low = SYS; low.heapMin = 80000; low.stackMin = 900;
  n = p.update(s, "sim", low, 2000, m, StatePublisher::FIELDS);   // Tiefstwerte gedrosselt (60 s)
  TEST_ASSERT_NULL(find(m, n, "sauna/system/heap_min"));
  TEST_ASSERT_NULL(find(m, n, "sauna/system/stack_min"));
  n = p.update(s, "sim", low, 61001, m, StatePublisher::FIELDS);
  TEST_ASSERT_EQUAL_STRING("80000", find(m, n, "sauna/system/heap_min")->payload);
  TEST_ASSERT_EQUAL_STRING("900", find(m, n, "sauna/system/stack_min")->payload);
  MqttSysInfo none{"192.0.2.57", "403c54d"};   // unbekannt: nichts senden
  StatePublisher q("sauna");
  n = q.update(s, "sim", none, 0, m, StatePublisher::FIELDS);
  TEST_ASSERT_NULL(find(m, n, "sauna/system/reset_reason"));
  TEST_ASSERT_NULL(find(m, n, "sauna/system/heap_min"));
  TEST_ASSERT_NULL(find(m, n, "sauna/system/heap_block_min"));
  TEST_ASSERT_NULL(find(m, n, "sauna/system/stack_min"));
}

void test_publisher_kleiner_puffer() {
  StatePublisher p("sauna");
  SaunaSnapshot s;
  MqttMsg m[3];
  TEST_ASSERT_EQUAL(3, p.update(s, "sim", SYS, 0, m, 3));   // nie über den Puffer hinaus
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_start_hot_humid_custom);
  RUN_TEST(test_ungueltige_custom_payloads);
  RUN_TEST(test_ausloeser);
  RUN_TEST(test_restzeit_und_einzelziele);
  RUN_TEST(test_unbekannte_und_fremde_topics);
  RUN_TEST(test_door_input);
  RUN_TEST(test_result_und_fehlermeldungen);
  RUN_TEST(test_publisher_voll_dann_nur_aenderungen_und_drosselung);
  RUN_TEST(test_publisher_sicherheit_und_wartezustand);
  RUN_TEST(test_publisher_ip_aenderung_und_ohne_wlan);
  RUN_TEST(test_publisher_chiptemperatur_und_flag);
  RUN_TEST(test_publisher_betriebswerte);
  RUN_TEST(test_publisher_kleiner_puffer);
  RUN_TEST(test_publisher_sync);
  RUN_TEST(test_publisher_bereit_um_nur_mit_modell_und_uhrzeit);
  RUN_TEST(test_befehl_eta_model);
  RUN_TEST(test_zeitstart_befehle_und_status);
  return UNITY_END();
}
