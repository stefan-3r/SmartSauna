// Native Tests: UI-Navigation, Wert-Dialoge, Summenregel, Meldungen, Schlafmodus (gegen echten Controller und SimPlant).
#include "haptic.h"
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include "controller.h"
#include "ui_controller.h"
#include "ui_text.h"
#include "sim_plant.h"

using namespace sauna;

struct Rig : ICmdSink {
  int restarts = 0;
  void restartDevice() override { restarts++; }
  SimPlant plant;
  SimSensors door;
  MemStorage store;
  SaunaController ctl;
  UiController ui;
  uint32_t now = 1000;
  Cmd last; int cmds = 0; int cfgs = 0;
  explicit Rig(Source src = Source::TOUCH) : ctl(plant, door, store), ui(*this, Config(), src) { ctl.begin(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); }
  void submit(const Cmd& c) override { last = c; cmds++; CmdResult r = ctl.submit(c, now); ui.onCmdResult(c.type, r, now); }
  void applyConfig(const Config& c) override { ctl.config() = c; cfgs++; }
  void run(uint32_t sek) {
    for (uint32_t i = 0; i < sek; i++) { plant.advance(1000); now += 1000; ctl.tick(now); ui.setSnapshot(ctl.snapshot(), now); ui.tick(now); }
  }
  void ev(UiEventType t, int idx = 0) { UiEvent e; e.type = t; e.index = idx; ui.onEvent(e, now); }
  const UiModel& m() { return ui.model(); }
  void plus(int n) { for (int i = 0; i < n; i++) ev(UiEventType::PLUS); }
  void minus(int n) { for (int i = 0; i < n; i++) ev(UiEventType::MINUS); }
};

void test_home_start_heiss_feucht() {
  Rig r;
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_TRUE(CmdType::START == r.last.type && Program::HEISS == r.last.program && Source::TOUCH == r.last.source);
  r.run(1);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.m().home.screen);
  r.ev(UiEventType::HOME_AUS);   // Aus ohne Bestätigung
  TEST_ASSERT_TRUE(CmdType::AUS == r.last.type);
  r.run(1);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.m().home.screen);
  TEST_ASSERT_TRUE(r.m().home.ungeluefet);
  r.ev(UiEventType::HOME_SKIP);
  TEST_ASSERT_TRUE(CmdType::UEBERSPRINGEN == r.last.type);
  r.run(1);
  r.ev(UiEventType::HOME_FEUCHT);
  TEST_ASSERT_TRUE(Program::FEUCHT == r.last.program);
}

void test_starttasten_beschriftung() {
  Rig r;
  TEST_ASSERT_EQUAL_STRING("90 °C · 3:00 h", r.m().heissInfo);
  TEST_ASSERT_EQUAL_STRING("55 °C · 75 % · 3:00 h", r.m().feuchtInfo);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 0); r.plus(5); r.ev(UiEventType::FERTIG);   // Menü, Programm, Heiß, Temperatur: 95 °C
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  TEST_ASSERT_EQUAL_STRING("95 °C · 3:00 h", r.m().heissInfo);   // folgt der Konfiguration
}

void test_programmwahl_wert_dialog_fertig_und_zurueck() {
  Rig r;
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
  TEST_ASSERT_EQUAL(5, r.m().itemCount);
  r.ev(UiEventType::ITEM, 0);   // Programm
  TEST_ASSERT_TRUE(UiScreen::PROGRAMM_WAHL == r.m().screen);
  TEST_ASSERT_EQUAL(3, r.m().itemCount);   // Heiß, Feucht, Frei starten (starten geht nur auf der Startseite oder bei "Frei")
  r.ev(UiEventType::ITEM, 0);   // Heiß
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  TEST_ASSERT_EQUAL(2, r.m().itemCount);   // Temperatur, Laufzeit (keine Feuchte bei Heiß)
  TEST_ASSERT_EQUAL_STRING("Temperatur", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("90 °C", r.m().items[0].value);
  r.ev(UiEventType::ITEM, 0);
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);
  TEST_ASSERT_TRUE(UiColor::ORANGE == r.m().dlgColor);
  r.plus(3);
  TEST_ASSERT_EQUAL_STRING("93 °C", r.m().dlgValue);
  r.ev(UiEventType::BACK);      // verwirft
  TEST_ASSERT_EQUAL_STRING("90 °C", r.m().items[0].value);
  TEST_ASSERT_EQUAL(0, r.cfgs);
  r.ev(UiEventType::ITEM, 0); r.plus(3); r.ev(UiEventType::FERTIG);   // übernimmt
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("93 °C", r.m().items[0].value);
  TEST_ASSERT_EQUAL(1, r.cfgs);
  TEST_ASSERT_EQUAL_FLOAT(93.0f, r.ctl.config().heiss.tSoll);   // Controller hat den neuen Programmwert
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::HOME_HEISS);
  r.run(1);
  TEST_ASSERT_EQUAL_FLOAT(93.0f, r.ctl.snapshot().tSoll);
}

void test_zeit_in_10_minuten_schritten() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 1);   // Programm, Heiß, Laufzeit
  TEST_ASSERT_EQUAL_STRING("3:00", r.m().dlgValue);
  r.minus(1);
  TEST_ASSERT_EQUAL_STRING("2:50", r.m().dlgValue);   // Raster 10 min wie am Griffin
  r.plus(200);
  TEST_ASSERT_EQUAL_STRING("4:00", r.m().dlgValue);   // oberer Anschlag restMax 4 h
}

void test_summenregel_in_der_ui() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 1);   // Programm, Feucht: 55 °C, 75 %
  r.ev(UiEventType::ITEM, 0); r.plus(15); r.ev(UiEventType::FERTIG);   // Temperatur 70 -> Feuchte 75 -> 70
  TEST_ASSERT_EQUAL_FLOAT(70.0f, r.ctl.config().feucht.tSoll);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, r.ctl.config().feucht.hSoll);
  TEST_ASSERT_EQUAL_STRING("70 %", r.m().items[1].value);   // Liste zeigt den angepassten Wert, ohne Erklärtext
  TEST_ASSERT_EQUAL_STRING("", r.m().message);
  r.ev(UiEventType::ITEM, 1); r.plus(20); r.ev(UiEventType::FERTIG);   // Feuchte 90 -> Temperatur 70 -> 50
  TEST_ASSERT_EQUAL_FLOAT(90.0f, r.ctl.config().feucht.hSoll);
  TEST_ASSERT_EQUAL_FLOAT(50.0f, r.ctl.config().feucht.tSoll);
}

void test_frei_feuchte_aus_und_starten() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 2);
  TEST_ASSERT_TRUE(r.m().showStart);
  r.ev(UiEventType::ITEM, 1);   // Feuchte, Startwert aus der Feucht-Vorgabe 75
  r.minus(70);                  // bis zum Mindestwert 20, dann "aus"
  r.minus(5);
  TEST_ASSERT_EQUAL_STRING("aus", r.m().dlgValue);
  r.minus(1);
  TEST_ASSERT_EQUAL_STRING("aus", r.m().dlgValue);
  r.plus(1);
  TEST_ASSERT_EQUAL_STRING("20 %", r.m().dlgValue);
  r.minus(1); r.ev(UiEventType::FERTIG);
  TEST_ASSERT_EQUAL_STRING("aus", r.m().items[1].value);
  r.ev(UiEventType::START);
  TEST_ASSERT_TRUE(CmdType::START == r.last.type && Program::FREI == r.last.program);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.last.hSoll);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.run(1);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.m().home.screen);
  TEST_ASSERT_EQUAL(0, r.cfgs);   // frei gilt nur für diesen Lauf, Programmwerte bleiben
}

void test_im_betrieb_restzeit_und_ziele() {
  Rig r;
  r.ev(UiEventType::HOME_FEUCHT); r.run(1);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0);   // Menü, Programm: im Betrieb die Werte des laufenden Gangs
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  TEST_ASSERT_EQUAL(3, r.m().itemCount);
  TEST_ASSERT_EQUAL_STRING("Restzeit", r.m().items[2].label);
  TEST_ASSERT_EQUAL_STRING("3:00", r.m().items[2].value);
  r.ev(UiEventType::ITEM, 2); r.minus(2); r.ev(UiEventType::FERTIG);
  TEST_ASSERT_TRUE(CmdType::SET_RESTZEIT == r.last.type);
  TEST_ASSERT_EQUAL_UINT32(170, r.last.minuten);
  r.run(1);
  TEST_ASSERT_EQUAL_UINT32(170 * 60 - 1, r.ctl.snapshot().restSek);
  r.ev(UiEventType::ITEM, 0); r.plus(30); r.ev(UiEventType::FERTIG);   // Temperatur 85 bei Feuchte 75: Summe 160 -> Feuchte 55
  TEST_ASSERT_TRUE(CmdType::SET_ZIELE == r.last.type);
  TEST_ASSERT_EQUAL_FLOAT(85.0f, r.last.tSoll);
  TEST_ASSERT_EQUAL_FLOAT(55.0f, r.last.hSoll);
  r.run(1);
  TEST_ASSERT_EQUAL_FLOAT(55.0f, r.ctl.snapshot().hSoll);
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);   // Liste, Menü
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_meldungen_und_sperren() {
  Rig d;   // Display: offene Tür sperrt den Start nicht (nur Anzeige)
  d.door.present = true; d.door.open = true;
  d.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_EQUAL_STRING("", d.m().message);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == d.ctl.snapshot().state);
  Rig r(Source::WEB);   // Web-UI ist Fernstart: gesperrt
  r.door.present = true; r.door.open = true;
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_EQUAL_STRING("Tür offen", r.m().message);
  r.run(4);
  TEST_ASSERT_EQUAL_STRING("Tür offen", r.m().message);
  r.run(2);
  TEST_ASSERT_EQUAL_STRING("", r.m().message);   // verschwindet von selbst
  r.door.open = false;
  r.plant.waterEmpty = true; r.run(1);
  TEST_ASSERT_TRUE(r.m().feuchtGesperrt);
  TEST_ASSERT_TRUE(r.m().status.wasser);
  int before = r.cmds;
  r.ev(UiEventType::HOME_FEUCHT);
  TEST_ASSERT_EQUAL(before, r.cmds);   // kein Befehl
  TEST_ASSERT_EQUAL_STRING("Verdampfer nachfüllen", r.m().message);
  r.plant.busUp = false; r.run(1);
  TEST_ASSERT_TRUE(r.m().status.bus);
}

void test_schlafmodus_wecken_und_schlucken() {
  Rig r;
  r.run(100);
  TEST_ASSERT_EQUAL(100, r.m().backlight);
  r.run(25);   // > 120 s ohne Berührung in AUS
  TEST_ASSERT_TRUE(r.m().sleeping);
  TEST_ASSERT_EQUAL(0, r.m().backlight);
  int before = r.cmds;
  r.ev(UiEventType::HOME_HEISS);   // weckende Berührung löst keine Taste aus
  TEST_ASSERT_EQUAL(before, r.cmds);
  TEST_ASSERT_FALSE(r.m().sleeping);
  r.now += 1000;   // nach der Schutzzeit (800 ms) gilt die nächste Taste
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_EQUAL(before + 1, r.cmds);
}

void test_laufend_nur_dimmen_und_zustandswechsel_weckt() {
  Rig r;
  r.ev(UiEventType::HOME_HEISS);
  r.run(62);   // der Zustandswechsel nach 1 s weckt, danach 60 s ohne Berührung
  TEST_ASSERT_FALSE(r.m().sleeping);
  TEST_ASSERT_EQUAL(20, r.m().backlight);   // gedimmt
  r.run(600);
  TEST_ASSERT_FALSE(r.m().sleeping);        // nie aus
  r.ctl.submit(Cmd::simple(CmdType::AUS, Source::MQTT), r.now);   // von außen ausgeschaltet: Zustandswechsel weckt
  r.run(1);
  TEST_ASSERT_EQUAL(100, r.m().backlight);
}

void test_wartet_bleibt_an_und_nur_gedimmt() {
  Rig r;
  r.ev(UiEventType::HOME_HEISS); r.run(1); r.ev(UiEventType::HOME_AUS); r.run(1);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.m().home.screen);
  r.run(130);
  TEST_ASSERT_FALSE(r.m().sleeping);
  TEST_ASSERT_EQUAL(20, r.m().backlight);   // gedimmt wie beim Heizen
  r.run(1800);
  TEST_ASSERT_FALSE(r.m().sleeping);        // nie aus
}

void test_fehler_weckt_display() {
  Rig r;
  r.run(130);
  TEST_ASSERT_TRUE(r.m().sleeping);
  r.plant.busUp = false; r.run(1);
  TEST_ASSERT_FALSE(r.m().sleeping);
  TEST_ASSERT_TRUE(r.m().status.bus);
}

void test_uhr_bei_aus() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);
  TEST_ASSERT_EQUAL_STRING("Uhr bei aus", r.m().items[5].label);
  TEST_ASSERT_EQUAL_STRING("Ein", r.m().items[5].value);   // Standard
  r.ev(UiEventType::ITEM, 5);
  TEST_ASSERT_EQUAL_STRING("Aus", r.m().items[5].value);
  r.ev(UiEventType::ITEM, 5);
  r.ui.setUhr(10 * 3600 + 9 * 60 + 37);
  r.run(200);
  TEST_ASSERT_TRUE(r.m().sleeping);
  TEST_ASSERT_TRUE(r.m().uhr);
  TEST_ASSERT_EQUAL(10, r.m().uhrStd); TEST_ASSERT_EQUAL(9, r.m().uhrMin); TEST_ASSERT_EQUAL(37, r.m().uhrSek);
  TEST_ASSERT_EQUAL(20, r.m().backlight);
  r.ui.setUhr(UINT32_MAX); r.run(1);   // ohne Uhrzeit: Display aus
  TEST_ASSERT_FALSE(r.m().uhr);
  TEST_ASSERT_EQUAL(0, r.m().backlight);
  r.ui.setUhr(0); r.ev(UiEventType::TOUCH);
  TEST_ASSERT_FALSE(r.m().sleeping);
  TEST_ASSERT_FALSE(r.m().uhr);
}

void test_system_und_lueften_manuell() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);
  TEST_ASSERT_TRUE(UiScreen::SYSTEM_LISTE == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Lüften nach", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("1:00", r.m().items[0].value);
  r.ev(UiEventType::ITEM, 0); r.plus(1); r.ev(UiEventType::FERTIG);
  TEST_ASSERT_EQUAL_UINT32(65, r.ctl.config().wartetimerMin);
  r.ev(UiEventType::ITEM, 6); r.minus(2); r.ev(UiEventType::FERTIG);   // Helligkeit normal 100 -> 80
  TEST_ASSERT_EQUAL(80, r.m().backlight);
  TEST_ASSERT_EQUAL(1, r.cfgs);   // Anzeige-Einstellungen gehen nicht an den Controller
  TEST_ASSERT_EQUAL(9, r.m().itemCount);   // Info steht im Menü, nicht mehr in System; letzte Zeile: Neustart
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 4);
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 2);   // Jetzt lüften (manuell)
  TEST_ASSERT_TRUE(CmdType::JETZT_LUEFTEN == r.last.type);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.run(1);
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.m().home.screen);
  r.ev(UiEventType::SOLL, 2);   // Tipp auf die Restzeit beim Lüften: Dialog Lüftdauer, Zurück auf die Startseite
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Lüftdauer", r.m().dlgLabel);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::HOME_ABBRECHEN);
  TEST_ASSERT_TRUE(CmdType::LUEFTEN_ABBRECHEN == r.last.type);
}

void test_status_tipp_oeffnet_info_mit_details() {
  Rig r;
  SystemInfo si; snprintf(si.ip, sizeof si.ip, "192.0.2.57"); snprintf(si.firmware, sizeof si.firmware, "403c54d");
  si.rssi = -67;
  r.ui.setSystemInfo(si);
  r.ui.setConnectivity(true, true, false);
  r.plant.busUp = false; r.run(1);   // Störung
  TEST_ASSERT_TRUE(r.m().status.bus);
  r.ev(UiEventType::STATUS, 3);
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  TEST_ASSERT_EQUAL(3, r.m().infoFokus);   // Tipp auf das WLAN-Symbol: Zeile WLAN
  TEST_ASSERT_EQUAL(7, r.m().itemCount);   // ohne Zeile "Anlage"
  TEST_ASSERT_EQUAL_STRING("Bus", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("keine Antwort", r.m().items[0].value);
  TEST_ASSERT_EQUAL(2, r.m().items[0].level);
  TEST_ASSERT_EQUAL_STRING("ok", r.m().items[1].value);       // Wasser
  TEST_ASSERT_EQUAL_STRING("kein Sensor", r.m().items[2].value);
  TEST_ASSERT_EQUAL_STRING("-67 dBm", r.m().items[3].value);
  TEST_ASSERT_EQUAL(0, r.m().items[3].level);
  TEST_ASSERT_EQUAL_STRING("192.0.2.57", r.m().items[4].value);
  TEST_ASSERT_EQUAL_STRING("getrennt", r.m().items[5].value);  // MQTT aktiv, aber nicht verbunden
  TEST_ASSERT_EQUAL_STRING("403c54d", r.m().items[6].value);
  r.ev(UiEventType::ITEM, 0);   // reine Anzeige: Tipp auf eine Zeile tut nichts
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_wasser_info_web_wie_geraet() {   // Gerät Web, AUS, Warnung steht (LE meldet keinen Alarm mehr), Tipp auf Leistensymbol, dann Zeile 1
  Rig r(Source::WEB);
  r.ui.settings().sleepAfterSec = 65535; r.ui.settings().dimAfterSec = 65535;
  r.plant.waterEmpty = true; r.run(1);
  r.plant.waterEmpty = false; r.run(200);
  TEST_ASSERT_TRUE(r.m().status.wasser);
  r.ev(UiEventType::STATUS, 1);
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  r.run(5);
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  TEST_ASSERT_TRUE(r.m().items[1].enabled);
  int n = r.cmds;
  r.ev(UiEventType::ITEM, 1);
  TEST_ASSERT_EQUAL(n + 1, r.cmds);
}

void test_wasser_bestaetigen_ueber_info_und_menu() {   // Klick auf die Wasserwarnung bzw. im Steuerungsmenü
  Rig r;
  r.plant.waterEmpty = true; r.run(1);
  TEST_ASSERT_TRUE(r.m().status.wasser);
  r.ev(UiEventType::GEAR);                                      // Menü: Zusatzzeile ganz oben nur bei Warnung
  TEST_ASSERT_EQUAL_STRING("Wasser aufgefüllt", r.m().items[0].label);
  TEST_ASSERT_EQUAL(6, r.m().itemCount);
  r.ev(UiEventType::BACK);
  r.plant.waterEmpty = false; r.run(1);                         // Tank gefüllt, die LE meldet keinen Alarm mehr; der Merker bleibt
  TEST_ASSERT_TRUE(r.m().status.wasser);
  r.ev(UiEventType::STATUS, 1);                                 // Tipp auf das Wassersymbol: Info, Zeile Wasser
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  int n = r.cmds;
  r.ev(UiEventType::ITEM, 1);
  TEST_ASSERT_EQUAL(n + 1, r.cmds);
  TEST_ASSERT_TRUE(CmdType::WASSER_GEFUELLT == r.last.type);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Wasser bestätigt", r.m().message);
  r.run(1);
  TEST_ASSERT_FALSE(r.m().status.wasser);                       // Warnung weg
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_EQUAL(5, r.m().itemCount);                        // Menü ohne Zusatzzeile
}

void test_info_zeigt_wasser_und_tuer() {
  Rig r;
  r.door.present = true; r.door.open = true; r.plant.waterEmpty = true; r.run(1);
  r.ev(UiEventType::STATUS);
  TEST_ASSERT_EQUAL_STRING("Wasser leer", r.m().items[1].label);
  TEST_ASSERT_EQUAL_STRING("aufgefüllt?", r.m().items[1].value);   // antippen bestätigt das Nachfüllen
  TEST_ASSERT_TRUE(r.m().items[1].enabled);
  TEST_ASSERT_EQUAL(1, r.m().items[1].level);
  TEST_ASSERT_EQUAL_STRING("offen", r.m().items[2].value);
  r.door.open = false; r.run(1);
  TEST_ASSERT_EQUAL_STRING("zu", r.m().items[2].value);
  r.door.known = false; r.run(1);   // Sensor ohne Meldung
  TEST_ASSERT_EQUAL_STRING("unbekannt", r.m().items[2].value);
  TEST_ASSERT_EQUAL(1, r.m().items[2].level);
  TEST_ASSERT_FALSE(r.m().status.tuer);
  Rig w(Source::WEB);
  w.door.present = true; w.door.known = false;
  w.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_EQUAL_STRING("Türsensor ohne Meldung", w.m().message);
}

void test_leiste_tuer_in_jedem_zustand() {
  Rig r;
  r.door.present = true; r.door.open = true; r.run(1);
  TEST_ASSERT_TRUE(r.m().status.tuer);                       // AUS, Tür offen
  r.door.open = false; r.run(1);
  TEST_ASSERT_FALSE(r.m().status.tuer);                      // geschlossen: kein Symbol
  r.ev(UiEventType::HOME_HEISS); r.run(1);
  r.door.open = true; r.run(1);
  TEST_ASSERT_TRUE(State::AUFHEIZEN == r.m().home.screen);
  TEST_ASSERT_TRUE(r.m().status.tuer);
  r.ctl.submit(Cmd::simple(CmdType::AUS, Source::TOUCH), r.now); r.run(1);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.m().home.screen);
  TEST_ASSERT_TRUE(r.m().status.tuer);
  r.ev(UiEventType::HOME_LUEFTEN); r.run(1);
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.m().home.screen);
  TEST_ASSERT_TRUE(r.m().status.tuer);
}

void test_leiste_mqtt_symbol_nur_wenn_aktiv() {
  Rig r;
  r.ui.setConnectivity(true, false, false); r.run(1);
  TEST_ASSERT_FALSE(r.m().status.mqttAktiv);
  r.ui.setConnectivity(true, true, false); r.run(1);
  TEST_ASSERT_TRUE(r.m().status.mqttAktiv); TEST_ASSERT_FALSE(r.m().status.mqtt);
  r.ui.setConnectivity(true, true, true); r.run(1);
  TEST_ASSERT_TRUE(r.m().status.mqtt);
}

void test_status_tipp_nur_auf_startseite() {
  Rig r;
  r.ev(UiEventType::GEAR);   // Menü
  r.ev(UiEventType::STATUS);
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
}

void test_info_bleibt_nach_programmende_stehen() {
  Rig r;
  r.ev(UiEventType::HOME_HEISS); r.run(1);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::BACK);   // ctx_ war BETRIEB
  r.ev(UiEventType::STATUS);
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
  r.ctl.submit(Cmd::simple(CmdType::AUS, Source::MQTT), r.now); r.run(1);   // Programm endet von außen
  TEST_ASSERT_TRUE(UiScreen::INFO == r.m().screen);
}

void test_tipp_auf_soll_springt_zum_dialog() {
  Rig r;
  r.ev(UiEventType::SOLL, 0);   // AUS: ohne Wirkung
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::HOME_HEISS); r.run(1);
  r.ev(UiEventType::SOLL, 1);   // Heißsauna hat keine Soll-Feuchte
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::SOLL, 0);
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Temperatur", r.m().dlgLabel);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::SOLL, 2);
  TEST_ASSERT_EQUAL_STRING("Restzeit", r.m().dlgLabel);
  r.minus(1); r.ev(UiEventType::FERTIG);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_empfehlung_anderer_gang_nach_erreichten_zielen() {
  Rig r;
  TEST_ASSERT_EQUAL(1, r.m().empfohlen);                                          // Vorgabe: zuletzt Feucht, also Heiß
  r.ev(UiEventType::HOME_FEUCHT); r.run(5); r.ev(UiEventType::HOME_AUS); r.run(1);   // Ziele nie erreicht: Merker unverändert
  r.ev(UiEventType::HOME_SKIP); r.run(1);
  TEST_ASSERT_EQUAL(1, r.m().empfohlen);
  TEST_ASSERT_EQUAL(0, r.store.gangSaves);
  r.ev(UiEventType::HOME_HEISS);
  for (int i = 0; i < 7200 && r.m().home.screen != State::BETRIEBSBEREIT; i++) r.run(1);
  TEST_ASSERT_TRUE(State::BETRIEBSBEREIT == r.m().home.screen);
  TEST_ASSERT_EQUAL(0, r.m().empfohlen);                                          // im Betrieb keine Tasten
  r.ev(UiEventType::HOME_AUS); r.run(1);
  TEST_ASSERT_TRUE(State::WARTET_AUF_LUEFTUNG == r.m().home.screen);
  TEST_ASSERT_EQUAL(0, r.m().empfohlen);                                          // WARTET: keine Hervorhebung
  r.ev(UiEventType::HOME_SKIP); r.run(1);
  TEST_ASSERT_TRUE(State::AUS == r.m().home.screen);
  TEST_ASSERT_EQUAL(2, r.m().empfohlen);                                          // AUS nach Heiß: Feucht
  TEST_ASSERT_EQUAL(1, r.store.gang);
}

void test_empfehlung_ueberlebt_neustart() {
  MemStorage store; store.gang = 1;                                               // zuletzt Heiß bis bereit
  SimPlant plant; SimSensors door;
  SaunaController ctl(plant, door, store);
  ctl.begin(1000);
  TEST_ASSERT_EQUAL(1, ctl.snapshot().letzterGang);
}

void test_menue_wird_verlassen_wenn_programm_endet() {
  Rig r;
  r.ev(UiEventType::HOME_HEISS); r.run(1);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0);
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  r.ctl.submit(Cmd::simple(CmdType::AUS, Source::MQTT), r.now); r.run(1);   // von außen aus
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

struct CaptureSink : ICmdSink {
  Cmd last; int cmds = 0; Config cfg; int cfgs = 0;
  void submit(const Cmd& c) override { last = c; cmds++; }
  void applyConfig(const Config& c) override { cfg = c; cfgs++; }
};

void test_web_instanz_quelle_und_eigene_navigation() {
  CaptureSink sink;
  UiController web(sink, Config(), Source::WEB);
  UiController disp(sink, Config(), Source::TOUCH);
  SaunaSnapshot s;   // AUS
  web.setSnapshot(s, 1000); disp.setSnapshot(s, 1000);
  UiEvent e; e.type = UiEventType::HOME_HEISS;
  web.onEvent(e, 1000);
  TEST_ASSERT_TRUE(Source::WEB == sink.last.source);
  disp.onEvent(e, 1000);
  TEST_ASSERT_TRUE(Source::TOUCH == sink.last.source);
  e.type = UiEventType::GEAR; web.onEvent(e, 1100);   // Navigation je Instanz unabhängig
  TEST_ASSERT_TRUE(UiScreen::MENU == web.model().screen);
  TEST_ASSERT_TRUE(UiScreen::HOME == disp.model().screen);
}

void test_config_sync_von_aussen_mit_sperre_nach_eigener_aenderung() {
  CaptureSink sink;
  UiController ui(sink, Config(), Source::WEB);
  SaunaSnapshot s;
  ui.setConfig(Config(), 0);
  ui.setSnapshot(s, 1000);
  Config c2; c2.heiss.tSoll = 70;                    // anderes Frontend hat geändert
  ui.setConfig(c2, 2000);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, ui.config().heiss.tSoll);
  UiEvent e;
  e.type = UiEventType::GEAR; ui.onEvent(e, 3000);
  e.type = UiEventType::ITEM; e.index = 0; ui.onEvent(e, 3000); ui.onEvent(e, 3000); ui.onEvent(e, 3000);   // Programm, Heiß, Temperatur
  e.type = UiEventType::PLUS; ui.onEvent(e, 3000);
  e.type = UiEventType::FERTIG; ui.onEvent(e, 3000);
  TEST_ASSERT_EQUAL(1, sink.cfgs);
  TEST_ASSERT_EQUAL_FLOAT(71.0f, sink.cfg.heiss.tSoll);
  Config stale; stale.heiss.tSoll = 70;              // Controller hat die Änderung noch nicht übernommen
  ui.setConfig(stale, 3500);
  TEST_ASSERT_EQUAL_FLOAT(71.0f, ui.config().heiss.tSoll);   // wird 1 s lang nicht überschrieben
  ui.setConfig(stale, 4500);
  TEST_ASSERT_EQUAL_FLOAT(70.0f, ui.config().heiss.tSoll);
}

void test_viewmodel_gesamtzeit() {
  SaunaSnapshot s;
  s.state = State::AUFHEIZEN; s.restSek = 2280; s.gesamtSek = 10800;
  ViewModel v = buildViewModel(s);
  TEST_ASSERT_EQUAL_STRING("0:38", v.restzeit);
  TEST_ASSERT_EQUAL_STRING("3:00", v.gesamt);
  TEST_ASSERT_EQUAL_UINT32(2280, v.restSek);
}

void test_text_renderer() {
  Rig r;
  char b[800];
  renderText(r.m(), b, sizeof b);
  TEST_ASSERT_NOT_NULL(strstr(b, "[HOME AUS]"));
  TEST_ASSERT_NOT_NULL(strstr(b, "Heiß"));
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0);
  renderText(r.m(), b, sizeof b);
  TEST_ASSERT_NOT_NULL(strstr(b, "0) Heiß 90 °C"));
  r.run(130);
  renderText(r.m(), b, sizeof b);
  TEST_ASSERT_NOT_NULL(strstr(b, "[Display aus]"));
}

void test_menue_zeilen_bleiben_an_ihrer_stelle() {   // , Variante A: Zahnrad immer dasselbe Menü
  Rig r;
  const char* fest[] = {"Programm", "Zeitstart", nullptr, "System", "Info"};
  auto pruefe = [&](const char* luefter, bool luefterAktiv) {
    r.ev(UiEventType::GEAR);
    TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
    TEST_ASSERT_EQUAL(5, r.m().itemCount);
    for (int i = 0; i < 5; i++) if (fest[i]) TEST_ASSERT_EQUAL_STRING(fest[i], r.m().items[i].label);
    TEST_ASSERT_EQUAL_STRING(luefter, r.m().items[2].label);
    TEST_ASSERT_EQUAL(luefterAktiv, r.m().items[2].enabled);
    r.ev(UiEventType::BACK); TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  };
  pruefe("Jetzt lüften", true);                                 // aus
  r.ev(UiEventType::HOME_FEUCHT); r.run(1);
  pruefe("Jetzt lüften", false);                                // läuft: Lüften gesperrt
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_EQUAL_STRING("Feucht", r.m().items[0].value);     // laufender Gang
  int n = r.cmds; r.ev(UiEventType::ITEM, 2);
  TEST_ASSERT_EQUAL(n, r.cmds);                                 // gesperrte Zeile tut nichts (Web sendet sie trotzdem)
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
  r.ev(UiEventType::BACK);
  r.ev(UiEventType::HOME_AUS); r.run(1);
  r.ev(UiEventType::HOME_LUEFTEN);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 2); r.run(1);   // Jetzt lüften
  TEST_ASSERT_TRUE(State::LUEFTEN_NACHHEIZEN == r.m().home.screen);
  pruefe("Lüften abbrechen", true);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 2);
  TEST_ASSERT_TRUE(CmdType::LUEFTEN_ABBRECHEN == r.last.type);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_zahnrad_von_unterseiten_aber_nicht_im_dialog() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);          // System
  TEST_ASSERT_TRUE(UiScreen::SYSTEM_LISTE == r.m().screen);
  r.ev(UiEventType::GEAR);                                      // von der Unterseite direkt ins Menü
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
  r.ev(UiEventType::GEAR);                                      // im Menü selbst ohne Wirkung
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);             // Zurück aus dem Menü: Startseite
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3); r.ev(UiEventType::ITEM, 0);   // Wert-Dialog Lüften nach
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);      // im Dialog gilt das Zahnrad nicht
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 4);          // Info
  r.ev(UiEventType::GEAR);
  TEST_ASSERT_TRUE(UiScreen::MENU == r.m().screen);
}

void test_programmwerte_im_menue_starten_nichts() {   // Heiß/Feucht nur Werte; Start nur bei Frei
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0);
  int n = r.cmds;
  r.ev(UiEventType::ITEM, 0); TEST_ASSERT_FALSE(r.m().showStart); r.ev(UiEventType::BACK);
  r.ev(UiEventType::ITEM, 1); TEST_ASSERT_FALSE(r.m().showStart); r.ev(UiEventType::BACK);
  r.ev(UiEventType::ITEM, 2); TEST_ASSERT_TRUE(r.m().showStart);
  TEST_ASSERT_EQUAL(n, r.cmds);
}

void test_ui_namen_eindeutig_und_wie_web_api() {   // POST /ui/event und `ui <name>` hängen an diesen Namen (webui_sauna.h)
  static const char* const API[] = {"touch", "heiss", "feucht", "aus", "lueften", "skip", "abbrechen", "gear", "back", "item", "plus", "minus",
                                    "fertig", "start", "soll", "status", "zeit", "pin", "licht", "show"};
  TEST_ASSERT_EQUAL(UI_EVENT_TYPES, (int)(sizeof API / sizeof API[0]));
  for (int i = 0; i < UI_EVENT_TYPES; i++) {
    TEST_ASSERT_EQUAL_STRING(API[i], uiEventName((UiEventType)i));
    for (int k = 0; k < i; k++) TEST_ASSERT_TRUE(strcmp(uiEventName((UiEventType)i), uiEventName((UiEventType)k)) != 0);
  }
  for (int i = 0; i <= (int)UiScreen::PIN; i++) TEST_ASSERT_TRUE(strcmp(uiScreenName((UiScreen)i), "?") != 0);
  TEST_ASSERT_EQUAL_STRING("WERT_DIALOG", uiScreenName(UiScreen::WERT_DIALOG));
}

void test_zeitstart_chip_oeffnet_zeitsteuerung() {   // Tipp auf den Zeitstart-Chip der Leiste (STATUS 6): direkt die Zeitsteuerung, Zurück auf die Startseite
  Rig r;
  r.ev(UiEventType::STATUS, 6);
  TEST_ASSERT_TRUE(UiScreen::ZEITSTART == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_zeitstart_menue_liste_dialog() {   // Menüzeile hinter Programm, Ein/Aus, Programm, Zielzeit mit Stunden-/Minutenpfeilen
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 1);
  TEST_ASSERT_TRUE(UiScreen::ZEITSTART == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Aktiv", r.m().items[0].label);
  TEST_ASSERT_EQUAL_STRING("Aus", r.m().items[0].value);
  TEST_ASSERT_EQUAL_STRING("Heiß", r.m().items[1].value);
  TEST_ASSERT_EQUAL_STRING("18:00", r.m().items[2].value);
  r.ev(UiEventType::ITEM, 11); r.run(1);                // Kachel Feucht
  TEST_ASSERT_EQUAL_STRING("Feucht", r.m().items[1].value);
  TEST_ASSERT_EQUAL(3, r.m().items[1].kind);
  TEST_ASSERT_EQUAL(1, r.m().items[0].kind);   // Schalter
  r.ev(UiEventType::ITEM, 10); r.run(1);
  TEST_ASSERT_EQUAL_STRING("Heiß", r.m().items[1].value);
  r.ev(UiEventType::ITEM, 11); r.run(1);
  r.ev(UiEventType::ITEM, 2);
  TEST_ASSERT_TRUE(UiScreen::ZEIT_DIALOG == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("18:00", r.m().dlgValue);
  r.ev(UiEventType::ZEIT, 0); r.ev(UiEventType::ZEIT, 0); r.ev(UiEventType::ZEIT, 2);   // Stunde +2, Minute +5
  TEST_ASSERT_EQUAL_STRING("20:05", r.m().dlgValue);
  for (int i = 0; i < 2; i++) r.ev(UiEventType::ZEIT, 3);   // 5 -> 0 -> 55 (Umlauf ohne Übertrag)
  TEST_ASSERT_EQUAL_STRING("20:55", r.m().dlgValue);
  r.ev(UiEventType::FERTIG); r.run(1);
  TEST_ASSERT_TRUE(UiScreen::ZEITSTART == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("20:55", r.m().items[2].value);
  r.ev(UiEventType::ITEM, 0); r.run(1);                 // scharf
  TEST_ASSERT_EQUAL_STRING("Ein", r.m().items[0].value);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_EQUAL_STRING("20:55", r.m().items[1].value);   // Menüzeile zeigt die Zielzeit
}

void test_licht_taste_und_automatik() {
  Rig r; r.run(2);
  r.ev(UiEventType::LICHT); r.run(1);
  TEST_ASSERT_TRUE(r.plant.licht); TEST_ASSERT_TRUE(r.m().status.licht);
  r.ev(UiEventType::LICHT); r.run(1);
  TEST_ASSERT_FALSE(r.plant.licht); TEST_ASSERT_FALSE(r.m().status.licht);
  r.ev(UiEventType::HOME_HEISS); r.run(1);
  TEST_ASSERT_TRUE(r.plant.licht);                      // Automatik: an beim Start
  r.ev(UiEventType::HOME_AUS); r.run(9 * 60);
  TEST_ASSERT_TRUE(r.plant.licht);
  r.run(2 * 60);
  TEST_ASSERT_FALSE(r.plant.licht);                     // aus 10 min nach Programmende
}

void test_licht_von_hand_hat_vorrang_und_automatik_abschaltbar() {
  Rig r; r.run(2);
  r.ev(UiEventType::HOME_HEISS); r.run(1); r.ev(UiEventType::HOME_AUS); r.run(1);
  r.ev(UiEventType::LICHT); r.ev(UiEventType::TOUCH); r.run(1); r.ev(UiEventType::LICHT); r.run(1);   // nach dem Ende aus und wieder an
  r.run(20 * 60);
  TEST_ASSERT_TRUE(r.plant.licht);
  Rig o; o.run(2);
  o.ctl.config().lichtNachMin = -1;
  o.ev(UiEventType::HOME_HEISS); o.run(2);
  TEST_ASSERT_FALSE(o.plant.licht);
}

void test_licht_bei_busausfall_abgelehnt() {
  Rig r; r.run(2);
  r.plant.busUp = false; r.run(1);
  TEST_ASSERT_TRUE(CmdResult::BUS_AUSGEFALLEN == r.ctl.submit(Cmd::licht(true, Source::MQTT), r.now));
}

void test_lichtautomatik_dialog_aus_und_null() {
  Rig r; r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3); r.ev(UiEventType::ITEM, 3);
  TEST_ASSERT_EQUAL_STRING("10 min", r.m().dlgValue);
  TEST_ASSERT_EQUAL_STRING("10 min nach Ende: Licht aus", r.m().dlgInfo[1]);
  r.minus(2);
  TEST_ASSERT_EQUAL_STRING("0 min", r.m().dlgValue);
  TEST_ASSERT_EQUAL_STRING("Ende: Licht aus", r.m().dlgInfo[1]);
  r.minus(2);
  TEST_ASSERT_EQUAL_STRING("aus", r.m().dlgValue);
  TEST_ASSERT_EQUAL_STRING("Lichtautomatik aus", r.m().dlgInfo[0]);
  TEST_ASSERT_EQUAL_STRING("", r.m().dlgInfo[1]);
  TEST_ASSERT_EQUAL(0, r.m().dlgFill);
  r.plus(1);
  TEST_ASSERT_EQUAL_STRING("0 min", r.m().dlgValue);
  r.ev(UiEventType::FERTIG);
  TEST_ASSERT_EQUAL(0, r.ctl.config().lichtNachMin);
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  r.ev(UiEventType::HOME_HEISS); r.run(2);
  TEST_ASSERT_TRUE(r.plant.licht);
  r.ev(UiEventType::HOME_AUS); r.run(2);
  TEST_ASSERT_FALSE(r.plant.licht);   // 0 min: aus mit dem Ende
}

void setUp() {}
void tearDown() {}

void test_helligkeit_wirkt_im_dialog_sofort() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);   // Menü -> System
  r.ev(UiEventType::ITEM, 6);                            // Hell normal (100 %)
  TEST_ASSERT_TRUE(UiScreen::WERT_DIALOG == r.m().screen);
  TEST_ASSERT_EQUAL(9, r.m().dlgSteps);                  // 10..100 in Zehnerschritten
  r.minus(3);
  TEST_ASSERT_EQUAL(70, r.m().backlight);                // Vorschau schon vor Fertig
  r.ev(UiEventType::BACK);
  TEST_ASSERT_EQUAL(100, r.m().backlight);               // ohne Fertig zurück auf den gespeicherten Wert
  r.ev(UiEventType::ITEM, 7);                            // Hell gedimmt (20 %)
  r.plus(2);
  TEST_ASSERT_EQUAL(30, r.m().backlight);                // der gedimmte Wert ist auch im wachen Zustand zu sehen
  r.ev(UiEventType::FERTIG);
  TEST_ASSERT_EQUAL(100, r.m().backlight);
}

void test_neustart_braucht_zwei_tipps() {
  Rig r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);   // Menü -> System
  r.ev(UiEventType::ITEM, 8);                            // erster Tipp: scharf
  TEST_ASSERT_EQUAL(0, r.restarts);
  TEST_ASSERT_EQUAL(1, r.m().items[8].level);
  r.run(6);                                              // nach 4 s nicht mehr scharf
  r.ev(UiEventType::ITEM, 8);
  TEST_ASSERT_EQUAL(0, r.restarts);
  r.ev(UiEventType::ITEM, 8);                            // zweiter Tipp innerhalb von 4 s
  TEST_ASSERT_EQUAL(1, r.restarts);
}

void test_nach_dem_aufwecken_kurz_keine_tasten() {
  Rig r;
  r.run(125);
  TEST_ASSERT_TRUE(r.m().sleeping);
  r.ev(UiEventType::TOUCH);                // weckt
  int before = r.cmds;
  r.now += 300; r.ev(UiEventType::HOME_HEISS);   // zweiter Tipp kurz danach: ignoriert
  TEST_ASSERT_EQUAL(before, r.cmds);
  r.now += 800; r.ev(UiEventType::HOME_HEISS);   // später: gilt
  TEST_ASSERT_EQUAL(before + 1, r.cmds);
}

void test_tasten_gesperrt_fuer_touch_treiber() {   // dieselbe Regel, nach der der Touch-Treiber den Druck-Stil unterdrückt
  Rig r;
  r.run(1);
  TEST_ASSERT_FALSE(r.ui.tastenGesperrt());
  r.run(125);
  TEST_ASSERT_TRUE(r.ui.tastenGesperrt());          // Display aus
  r.ev(UiEventType::TOUCH);                         // weckt
  TEST_ASSERT_FALSE(r.m().sleeping);
  TEST_ASSERT_TRUE(r.ui.tastenGesperrt());          // Schutzzeit
  r.now += 900; r.ui.tick(r.now);
  TEST_ASSERT_FALSE(r.ui.tastenGesperrt());
  r.now += 0x80000000u; r.ev(UiEventType::TOUCH);    // lange danach (Abstand über 2^31 ms): abgelaufene Schutzzeit sperrt nicht wieder
  TEST_ASSERT_FALSE(r.ui.tastenGesperrt());
}

// ---- Kindersicherung ----
static void code(Rig& r, int c) { for (int teiler = 1000; teiler; teiler /= 10) r.ev(UiEventType::PIN, c / teiler % 10); }
struct Gesichert : Rig {
  PinLock lock;
  explicit Gesichert(Source src = Source::TOUCH) : Rig(src) { lock.setzen(1234); ui.setPinLock(&lock); ui.tick(now); }
};

void test_pin_start_erst_nach_richtigem_code() {
  Gesichert r;
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_TRUE(UiScreen::PIN == r.m().screen);
  TEST_ASSERT_EQUAL(0, r.cmds);
  code(r, 1111);
  TEST_ASSERT_TRUE(r.m().pinFehler);
  TEST_ASSERT_EQUAL(0, r.cmds);
  code(r, 1234);
  TEST_ASSERT_EQUAL(1, r.cmds);
  TEST_ASSERT_TRUE(CmdType::START == r.last.type && Program::HEISS == r.last.program);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.run(1);
  r.ev(UiEventType::HOME_AUS);   // Aus ohne Code
  TEST_ASSERT_TRUE(CmdType::AUS == r.last.type);
  r.run(1);
  r.ev(UiEventType::HOME_LUEFTEN);
  TEST_ASSERT_TRUE(UiScreen::PIN == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  TEST_ASSERT_EQUAL(2, r.cmds);
}

void test_pin_zeitstart_und_frei() {
  Gesichert r;
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 1); r.ev(UiEventType::ITEM, 0);   // Zeitstart scharf
  TEST_ASSERT_TRUE(UiScreen::PIN == r.m().screen);
  code(r, 1234);
  TEST_ASSERT_TRUE(UiScreen::ZEITSTART == r.m().screen);
  TEST_ASSERT_TRUE(CmdType::ZEIT_AN == r.last.type);
  r.run(1);
  const int vor = r.cmds;
  r.ev(UiEventType::ITEM, 0);   // ausschalten ohne Code
  TEST_ASSERT_EQUAL(vor + 1, r.cmds);
  r.ev(UiEventType::BACK); r.ev(UiEventType::BACK);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 0); r.ev(UiEventType::ITEM, 2); r.ev(UiEventType::START);   // Frei starten
  TEST_ASSERT_TRUE(UiScreen::PIN == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::WERT_LISTE == r.m().screen);
  r.ev(UiEventType::START); code(r, 1234);
  TEST_ASSERT_TRUE(CmdType::START == r.last.type);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_pin_vergeben_und_ausschalten() {
  Rig r;
  PinLock lock;
  r.ui.setPinLock(&lock);
  r.ev(UiEventType::GEAR); r.ev(UiEventType::ITEM, 3);
  TEST_ASSERT_EQUAL(10, r.m().itemCount);
  TEST_ASSERT_EQUAL_STRING("Kindersicherung", r.m().items[8].label);
  r.ev(UiEventType::ITEM, 8); code(r, 4711); code(r, 4712);
  TEST_ASSERT_FALSE(lock.aktiv());
  TEST_ASSERT_TRUE(r.m().pinFehler);
  code(r, 4711); code(r, 4711);
  TEST_ASSERT_TRUE(lock.aktiv());
  TEST_ASSERT_TRUE(UiScreen::SYSTEM_LISTE == r.m().screen);
  TEST_ASSERT_TRUE(r.m().kindersicherung);
  r.ev(UiEventType::ITEM, 8); code(r, 1111);
  TEST_ASSERT_TRUE(lock.aktiv());
  code(r, 4711);
  TEST_ASSERT_FALSE(lock.aktiv());
}

void test_pin_sperre_nach_fehlversuchen() {
  Gesichert r;
  r.ev(UiEventType::HOME_HEISS);
  for (int i = 0; i < 5; i++) code(r, 1111);
  TEST_ASSERT_EQUAL(60, r.m().pinSperreSek);
  code(r, 1234);   // während der Sperre zählt nichts
  TEST_ASSERT_EQUAL(0, r.cmds);
  r.ev(UiEventType::BACK); r.run(61); r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_EQUAL(0, r.m().pinSperreSek);
  code(r, 1111);
  TEST_ASSERT_EQUAL(300, r.m().pinSperreSek);
  PinLock neu; neu.load(1234, 7, 0);   // Neustart: Sperre beginnt von vorn
  TEST_ASSERT_EQUAL_UINT32(15u * 60000u, neu.sperreMs(0));
  TEST_ASSERT_FALSE(neu.pruefen(1234, 1000));
  TEST_ASSERT_TRUE(neu.pruefen(1234, 15u * 60000u));
}

void test_pin_abbruch_nach_leerlauf_und_zustandswechsel() {
  Gesichert r;
  r.ev(UiEventType::HOME_HEISS); r.run(31);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  r.ev(UiEventType::HOME_HEISS);
  r.submit(Cmd::start(Program::HEISS, Source::MQTT)); r.run(1);   // Start von außen, ohne Code
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_pin_fernstart_prueft_erst_die_tuer() {
  Gesichert r(Source::WEB);
  r.door.present = true; r.door.known = true; r.door.open = true; r.run(1);
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
  TEST_ASSERT_EQUAL_STRING("Tür offen", r.m().message);
  r.door.open = false; r.run(1);
  r.ev(UiEventType::HOME_HEISS);
  TEST_ASSERT_TRUE(UiScreen::PIN == r.m().screen);
}

void test_pin_schloss_oeffnet_system() {
  Gesichert r;
  r.ev(UiEventType::STATUS, 8);
  TEST_ASSERT_TRUE(UiScreen::SYSTEM_LISTE == r.m().screen);
  r.ev(UiEventType::BACK);
  TEST_ASSERT_TRUE(UiScreen::HOME == r.m().screen);
}

void test_meldungsarten() {
  Rig r;
  r.ui.onCmdResult(CmdType::START, CmdResult::TUER_OFFEN, r.now); r.ui.tick(r.now);
  TEST_ASSERT_TRUE(MsgArt::WARNUNG == r.m().messageArt);
  r.ui.onCmdResult(CmdType::START, CmdResult::BUS_AUSGEFALLEN, r.now); r.ui.tick(r.now);
  TEST_ASSERT_TRUE(MsgArt::STOERUNG == r.m().messageArt);
  r.ui.onCmdResult(CmdType::WASSER_GEFUELLT, CmdResult::FALSCHER_ZUSTAND, r.now); r.ui.tick(r.now);
  TEST_ASSERT_TRUE(MsgArt::INFO == r.m().messageArt);
}

// ---- Haptik (sauna_ui/haptic.h): gewählte Effekte und Drehrad-Drosselung ----
void test_haptik_effekte() {
  TEST_ASSERT_EQUAL_UINT8(1, hapticEffect(HapticEvent::PRESS));
  TEST_ASSERT_EQUAL_UINT8(5, hapticEffect(HapticEvent::RELEASE));
  TEST_ASSERT_EQUAL_UINT8(17, hapticEffect(HapticEvent::PRESS_BIG));
  TEST_ASSERT_EQUAL_UINT8(19, hapticEffect(HapticEvent::RELEASE_BIG));
  TEST_ASSERT_EQUAL_UINT8(24, hapticEffect(HapticEvent::DIAL));
}
void test_haptik_drehrad_gedrosselt() {
  HapticThrottle d;
  TEST_ASSERT_TRUE(d.allow(HapticEvent::DIAL, 0));
  TEST_ASSERT_FALSE(d.allow(HapticEvent::DIAL, 69));
  TEST_ASSERT_TRUE(d.allow(HapticEvent::PRESS, 69));   // Tasten nie gedrosselt
  TEST_ASSERT_TRUE(d.allow(HapticEvent::DIAL, 70));
  TEST_ASSERT_FALSE(d.allow(HapticEvent::DIAL, 100));
  TEST_ASSERT_TRUE(d.allow(HapticEvent::DIAL, 0xFFFFFFF0u));
  TEST_ASSERT_TRUE(d.allow(HapticEvent::DIAL, 0x40u));   // Überlauf von millis()
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_home_start_heiss_feucht);
  RUN_TEST(test_starttasten_beschriftung);
  RUN_TEST(test_programmwahl_wert_dialog_fertig_und_zurueck);
  RUN_TEST(test_zeit_in_10_minuten_schritten);
  RUN_TEST(test_summenregel_in_der_ui);
  RUN_TEST(test_frei_feuchte_aus_und_starten);
  RUN_TEST(test_im_betrieb_restzeit_und_ziele);
  RUN_TEST(test_meldungen_und_sperren);
  RUN_TEST(test_schlafmodus_wecken_und_schlucken);
  RUN_TEST(test_laufend_nur_dimmen_und_zustandswechsel_weckt);
  RUN_TEST(test_wartet_bleibt_an_und_nur_gedimmt);
  RUN_TEST(test_fehler_weckt_display);
  RUN_TEST(test_uhr_bei_aus);
  RUN_TEST(test_licht_taste_und_automatik);
  RUN_TEST(test_licht_von_hand_hat_vorrang_und_automatik_abschaltbar);
  RUN_TEST(test_licht_bei_busausfall_abgelehnt);
  RUN_TEST(test_lichtautomatik_dialog_aus_und_null);
  RUN_TEST(test_system_und_lueften_manuell);
  RUN_TEST(test_status_tipp_oeffnet_info_mit_details);
  RUN_TEST(test_info_zeigt_wasser_und_tuer);
  RUN_TEST(test_wasser_bestaetigen_ueber_info_und_menu);
  RUN_TEST(test_wasser_info_web_wie_geraet);
  RUN_TEST(test_menue_zeilen_bleiben_an_ihrer_stelle);
  RUN_TEST(test_zahnrad_von_unterseiten_aber_nicht_im_dialog);
  RUN_TEST(test_programmwerte_im_menue_starten_nichts);
  RUN_TEST(test_leiste_tuer_in_jedem_zustand);
  RUN_TEST(test_leiste_mqtt_symbol_nur_wenn_aktiv);
  RUN_TEST(test_status_tipp_nur_auf_startseite);
  RUN_TEST(test_info_bleibt_nach_programmende_stehen);
  RUN_TEST(test_menue_wird_verlassen_wenn_programm_endet);
  RUN_TEST(test_empfehlung_anderer_gang_nach_erreichten_zielen);
  RUN_TEST(test_empfehlung_ueberlebt_neustart);
  RUN_TEST(test_web_instanz_quelle_und_eigene_navigation);
  RUN_TEST(test_config_sync_von_aussen_mit_sperre_nach_eigener_aenderung);
  RUN_TEST(test_viewmodel_gesamtzeit);
  RUN_TEST(test_tipp_auf_soll_springt_zum_dialog);
  RUN_TEST(test_text_renderer);
  RUN_TEST(test_helligkeit_wirkt_im_dialog_sofort);
  RUN_TEST(test_neustart_braucht_zwei_tipps);
  RUN_TEST(test_nach_dem_aufwecken_kurz_keine_tasten);
  RUN_TEST(test_tasten_gesperrt_fuer_touch_treiber);
  RUN_TEST(test_ui_namen_eindeutig_und_wie_web_api);
  RUN_TEST(test_zeitstart_chip_oeffnet_zeitsteuerung);
  RUN_TEST(test_zeitstart_menue_liste_dialog);
  RUN_TEST(test_pin_start_erst_nach_richtigem_code);
  RUN_TEST(test_pin_fernstart_prueft_erst_die_tuer);
  RUN_TEST(test_pin_zeitstart_und_frei);
  RUN_TEST(test_pin_vergeben_und_ausschalten);
  RUN_TEST(test_pin_schloss_oeffnet_system);
  RUN_TEST(test_meldungsarten);
  RUN_TEST(test_haptik_effekte);
  RUN_TEST(test_haptik_drehrad_gedrosselt);
  RUN_TEST(test_pin_sperre_nach_fehlversuchen);
  RUN_TEST(test_pin_abbruch_nach_leerlauf_und_zustandswechsel);
  return UNITY_END();
}
