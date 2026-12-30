#pragma once
#include <math.h>
#include <stdint.h>
#include "sauna_features.h"

// Kern der Saunasteuerung (docs/de/architektur.md, Abschnitte 3-5; Zustände docs/de/ui.md).
// Rein: kein Arduino, keine Heap-Allokation im Regelpfad. Zeit kommt als Parameter (Millisekunden, Überlauf-sicher).
namespace sauna {

enum class State : uint8_t { AUS, WARTET_AUF_LUEFTUNG, AUFHEIZEN, BETRIEBSBEREIT, LUEFTEN_NACHHEIZEN };
enum class Program : uint8_t { KEINS, HEISS, FEUCHT, FREI };
enum class Source : uint8_t { TOUCH, WEB, MQTT, INTERN };

enum class CmdType : uint8_t {
  START,              // program, bei FREI tSoll/hSoll/minuten (hSoll 0 = nur Ofen)
  AUS,                // im Betrieb: ausschalten; in LÜFTEN: wie Abbrechen; sonst ohne Wirkung
  JETZT_LUEFTEN,      // aus WARTET_AUF_LÜFTUNG oder AUS (manuell)
  UEBERSPRINGEN,      // aus WARTET_AUF_LÜFTUNG
  LUEFTEN_ABBRECHEN,  // aus LÜFTEN_NACHHEIZEN
  SET_RESTZEIT,       // im Betrieb: Restzeit in Minuten
  SET_ZIELE,          // im Betrieb: tSoll/hSoll, nur für diesen Gang
  SET_TEMPERATUR,     // im Betrieb: nur tSoll (hSoll bleibt), z. B. MQTT
  SET_FEUCHTE,        // im Betrieb: nur hSoll (tSoll bleibt), z. B. MQTT
  WASSER_GEFUELLT,    // Nutzer bestätigt: Wasserbehälter wieder gefüllt (hebt die Wasserwarnung auf, die Feuchte wird neu gestartet)
  SET_MODELL,         // Vorhersage per Heizmodell an/aus (minuten 1/0), jederzeit; persistent
  ZEIT_AN,            // Zeitstart scharf/aus (minuten 1/0); scharf setzen startet bei bereits laufendem Zeitfenster sofort
  ZEIT_UHR,           // Zielzeit "bereit um" als Minuten seit Mitternacht (0..1439)
  ZEIT_PROG,          // Programm des Zeitstarts: HEISS oder FEUCHT
  LICHT               // Saunalicht an/aus (minuten 1/0), jederzeit
};

// Befehl (POD, Transport per Queue). Quelle ist für Anzeige/Log, nicht für die Prüfung: alle Quellen laufen durch dieselbe Prüfung.
struct Cmd {
  CmdType type = CmdType::AUS;
  Source source = Source::INTERN;
  Program program = Program::KEINS;
  float tSoll = 0, hSoll = 0;
  uint32_t minuten = 0;

  static Cmd start(Program p, Source s) { Cmd c; c.type = CmdType::START; c.program = p; c.source = s; return c; }
  static Cmd startFrei(float t, float h, uint32_t min, Source s) {
    Cmd c = start(Program::FREI, s); c.tSoll = t; c.hSoll = h; c.minuten = min; return c;
  }
  static Cmd simple(CmdType t, Source s) { Cmd c; c.type = t; c.source = s; return c; }
  static Cmd restzeit(uint32_t min, Source s) { Cmd c = simple(CmdType::SET_RESTZEIT, s); c.minuten = min; return c; }
  static Cmd ziele(float t, float h, Source s) { Cmd c = simple(CmdType::SET_ZIELE, s); c.tSoll = t; c.hSoll = h; return c; }
  static Cmd temperatur(float t, Source s) { Cmd c = simple(CmdType::SET_TEMPERATUR, s); c.tSoll = t; return c; }
  static Cmd zeitAn(bool an, Source s) { Cmd c = simple(CmdType::ZEIT_AN, s); c.minuten = an ? 1 : 0; return c; }
  static Cmd zeitUhr(uint32_t minVonMitternacht, Source s) { Cmd c = simple(CmdType::ZEIT_UHR, s); c.minuten = minVonMitternacht; return c; }
  static Cmd zeitProg(Program p, Source s) { Cmd c = simple(CmdType::ZEIT_PROG, s); c.program = p; return c; }
  static Cmd licht(bool an, Source s) { Cmd c = simple(CmdType::LICHT, s); c.minuten = an ? 1 : 0; return c; }
  static Cmd modell(bool an, Source s) { Cmd c = simple(CmdType::SET_MODELL, s); c.minuten = an ? 1 : 0; return c; }
  static Cmd feuchte(float h, Source s) { Cmd c = simple(CmdType::SET_FEUCHTE, s); c.hSoll = h; return c; }
};

enum class CmdResult : uint8_t {
  OK,
  FALSCHER_ZUSTAND,
  TUER_OFFEN,        // nur beim Programmstart geprüft, nur Fernstart (nicht Touch)
  TUER_UNBEKANNT,    // Türsensor vorhanden, aber nicht erreichbar oder ohne Meldung (nur Fernstart)
  WASSER_LEER,       // Feuchte nicht möglich
  BUS_AUSGEFALLEN,   // Annahme: ohne Rückmeldung der Leistungseinheit kein Start (nicht entschieden, docs/de/architektur.md)
  WERT_UNZULAESSIG   // außerhalb der Plausibilitätsgrenzen
};

// Fehlerbits (Snapshot.fehler)
enum : uint8_t { ERR_BUS = 1, ERR_WASSER = 2 };

// Abgleich zwischen Soll des Controllers und Ist der Leistungseinheit: der Controller springt sofort in den neuen Zustand, die LE zieht erst nach
// (Befehlsfolge, Abfragezyklen). AUSSTEHEND = Anzeige blinkt ein Licht, die Bedienung bleibt frei; GESTOERT = LE setzt den Befehl nicht um (Dauerlicht).
enum class SyncState : uint8_t { OK, AUSSTEHEND, GESTOERT };

// --- Port IPlant (Leistungseinheit) ---
enum class PlantMode : uint8_t { AUS, HEIZEN, LUEFTEN };

struct PlantStatus {
  bool valid = false;            // Bus lebt, Werte frisch
  float tIst = NAN, hIst = NAN;
  bool ofen = false, verdampfer = false, luefter = false;
  bool licht = false;
  bool heiztOfen = false, heiztVerdampfer = false;   // Heizbits (Antwort auf 64, Byte 2: 0x04/0x08): Heizung gerade an; Schaltbit an + Heizbit aus = Ziel erreicht oder Wasser leer
  bool wasserLeer = false;       // Alarm der LE: Wasserbehälter leer
  // Für die Übernahme eines laufenden Programms nach dem Neustart (SaunaController::adopt); NAN = unbekannt. Sollwerte (tSoll/hSoll) sind nur
  // bekannt aus den Soll-Abfragen oder einem auf dem Bus gesehenen Befehl, die Restdauer kommt aus der Antwort auf 65.
  float restMin = NAN;
  bool nachlauf = false;         // LE im Nachlauf (Lüften; Schaltbyte 0x80); nachlaufMin = Restdauer aus der Antwort auf 25, NAN = unbekannt
  float nachlaufMin = NAN;
  float tSoll = NAN, hSoll = NAN;
  SyncState sync = SyncState::OK;   // nur im Schreibmodus mit gültigem Bus; Simulation und Beobachtung liefern immer OK
};

struct PlantCommand {
  PlantMode mode = PlantMode::AUS;
  float tSoll = 0, hSoll = 0;    // hSoll 0 = Verdampfer aus
  bool luefter = false;
  uint16_t dauerMin = 0;         // verbleibende Programmdauer (Minuten) ab dem Befehl; die Leistungseinheit beendet danach selbst (Totmannfunktion). Nicht Teil des Vergleichs
  uint8_t wasserQuit = 0;        // zählt "Wasser aufgefüllt": jede Erhöhung = einmal Verdampfer aus und wieder ein wie am Bedienteil (quittiert den Wasseralarm der LE)
  // Licht ist kein Sollwert, sondern ein Einmal-Auftrag (nicht Teil des Vergleichs): er weckt keine ruhende Sitzung und lässt Ofen und Verdampfer unberührt
  bool licht = false;
  uint8_t lichtNr = 0;           // jede Änderung = "licht" einmal an die LE bringen
  bool operator==(const PlantCommand& o) const {
    return mode == o.mode && tSoll == o.tSoll && hSoll == o.hSoll && luefter == o.luefter && wasserQuit == o.wasserQuit;
  }
  bool operator!=(const PlantCommand& o) const { return !(*this == o); }
};

class IPlant {
 public:
  virtual ~IPlant() = default;
  virtual PlantStatus status() = 0;
  virtual void command(const PlantCommand& c) = 0;
};

// --- Port ISensors (Eingänge, die nicht vom Bus kommen) ---
class ISensors {
 public:
  virtual ~ISensors() = default;
  virtual bool doorPresent() = 0;   // false: kein Sensor verbaut, Türprüfung entfällt (Annahme)
  virtual bool doorOpen() = 0;
  virtual bool doorKnown() { return true; }   // false: Sensor vorhanden, Zustand unbekannt (Ausfall/keine Meldung)
};

struct ProgramValues { float tSoll; float hSoll; uint32_t minuten; };
// Zuletzt laufendes Programm (nur im Betrieb gefüllt, sonst program = KEINS): überlebt den Neustart, damit ein laufendes Programm übernommen werden kann,
// obwohl die Leistungseinheit ihre Sollwerte nicht meldet.
struct ProgramMemo {
  uint8_t program = 0;      // Program (0 = keins)
  float tSoll = 0, hSoll = 0;
  uint32_t minuten = 0;     // Gesamtdauer des Programms
  bool operator==(const ProgramMemo& o) const { return program == o.program && tSoll == o.tSoll && hSoll == o.hSoll && minuten == o.minuten; }
  bool operator!=(const ProgramMemo& o) const { return !(*this == o); }
};
// Zeitstart: zur Zielzeit soll die Sauna bereit sein; der Controller rechnet mit der Heizprognose zurück und startet das Programm selbst.
// Gilt einmal ("das nächste Mal"): nach dem Start oder Verfall schaltet sich der Zeitstart aus. Überlebt den Neustart.
struct ZeitStart {
  bool an = false;
  uint8_t prog = 1;       // 1 Heiß, 2 Feucht
  uint16_t min = 18 * 60; // Zielzeit, Minuten seit Mitternacht
  bool operator==(const ZeitStart& o) const { return an == o.an && prog == o.prog && min == o.min; }
  bool operator!=(const ZeitStart& o) const { return !(*this == o); }
};
// Ergebnis des letzten Zeitstart-Versuchs (Snapshot.zeitErg, MQTT schedule/result)
enum : uint8_t { ZE_KEIN = 0, ZE_GESTARTET = 1, ZE_ZUSTAND = 2, ZE_TUER = 3, ZE_WASSER = 4, ZE_BUS = 5, ZE_WERT = 6 };
struct Config;
struct EtaModel;

// --- Port IStorage (NVS): Merker "ungelüftet" und Programmwerte überleben Neustart ---
class IStorage {
 public:
  virtual ~IStorage() = default;
  virtual bool loadUngeluefet() = 0;
  virtual void saveUngeluefet(bool v) = 0;   // wird nur bei Änderung aufgerufen
  virtual bool loadConfig(Config&) { return false; }       // false: nichts gespeichert, Standardwerte gelten
  virtual void saveConfig(const Config&) {}                // nur bei Änderung aufrufen
  virtual bool loadEta(EtaModel&) { return false; }        // gelernte Aufheizzeiten (eta.h); false: nichts gespeichert
  virtual void saveEta(const EtaModel&) {}                 // einmal je abgeschlossenem Aufheizen
  virtual bool loadModellAktiv() { return false; }          // Heizmodell für die Vorhersage aktiviert (Standard aus)
  virtual void saveModellAktiv(bool) {}
  virtual bool loadProgram(ProgramMemo&) { return false; } // false: nichts gespeichert
  virtual void saveProgram(const ProgramMemo&) {}          // nur bei Änderung (Start, Zielwerte, Restzeit, Ende)
  virtual bool loadZeitStart(ZeitStart&) { return false; } // false: nichts gespeichert (Zeitstart aus)
  virtual void saveZeitStart(const ZeitStart&) {}          // nur bei Änderung (Einstellen, Start, Verfall)
  virtual uint8_t loadLetzterGang() { return 2; }          // zuletzt bis BETRIEBSBEREIT gekommener Gang: 1 Heiß, 2 Feucht (Vorgabe, nichts gespeichert)
  virtual void saveLetzterGang(uint8_t) {}                 // nur bei Änderung (Ziele erreicht)
};

// Konfiguration mit den Standardwerten.
struct Config {
  ProgramValues heiss{90.0f, 0.0f, 180};
  ProgramValues feucht{55.0f, 75.0f, 180};
  uint32_t wartetimerMin = 60;
  uint32_t luftdauerMin = 45;
  float luftTempC = 40.0f;
  // Plausibilitätsgrenzen, unabhängig vom Display
  float tMin = 40.0f, tMax = 110.0f;   // Untergrenzen wie im Planer: darunter wird nichts an die LE gesendet
  float hMin = 20.0f, hMax = 100.0f;
  float tPlusHMax = 140.0f;   // Zusatzregel: Temperatur + Feuchte <= 140 bei Feuchtbetrieb
  static constexpr uint32_t REST_MAX_MIN = 4 * 60;   // längste einstellbare Dauer
  uint32_t restMaxMin = REST_MAX_MIN;
  void anheben(ProgramValues& p) const {
    if (p.tSoll < tMin) p.tSoll = tMin;
    if (p.hSoll > 0 && p.hSoll < hMin) p.hSoll = hMin;
  }
  void begrenze() {   // nach dem Laden aus dem Speicher: alte Blobs können Werte außerhalb der Grenzen tragen
    restMaxMin = REST_MAX_MIN;
    tMin = Config{}.tMin; hMin = Config{}.hMin;
    anheben(heiss); anheben(feucht);
    if (luftTempC < tMin) luftTempC = tMin;
    if (heiss.minuten > restMaxMin) heiss.minuten = restMaxMin;
    if (feucht.minuten > restMaxMin) feucht.minuten = restMaxMin;
  }
  // "Ziel erreicht": Toleranz und Mindestdauer
  float zielToleranz = 0.0f;
  uint32_t zielHaltenMs = 0;
  // Neue Felder nur am Ende anhängen (gespeicherte Blobs bleiben lesbar, nvs_storage.h)
  int32_t lichtNachMin = 10;    // Licht-Automatik: an beim Start, aus so viele Minuten nach Programmende (0 = mit dem Ende); -1 = Automatik aus
};

// Unveränderlicher Stand für alle Frontends.
struct SaunaSnapshot {
  uint32_t seq = 0;
  State state = State::AUS;
  Program program = Program::KEINS;
  float tIst = NAN, hIst = NAN;
  float tSoll = 0, hSoll = 0;      // hSoll 0 = ohne Feuchte
  float tStart = NAN, hStart = NAN; // Ist-Werte beim Start (für Fortschrittsbalken)
  bool feuchteAktiv = false;       // Verdampfer im Programm aktiv (false bei Heiß oder Wasser leer)
  uint32_t restSek = 0;            // Restlaufzeit, Wartetimer oder Lüft-Countdown je nach Zustand
  uint32_t gesamtSek = 0;          // Bezugswert dazu (für den rückwärts laufenden Balken)
  uint32_t etaSek = 0xFFFFFFFFu;   // AUFHEIZEN: geschätzte Zeit bis bereit, auf volle Minuten aufgerundet; 0xFFFFFFFF = keine Schätzung
  uint32_t etaStartSek = 0;        // größte Modellprognose seit Programmstart (Bezug für den Balken); 0 = keine
  uint16_t uhrMin = 0xFFFF;        // Uhrzeit in Minuten seit Mitternacht (von der Plattform gesetzt, SNTP), 0xFFFF unbekannt
  bool etaModell = false;          // etaSek stammt vom Heizmodell (nur wenn aktiviert und gültig); nur dann zeigen die Frontends Zeitstrahl und "bereit ca."
  bool modellAktiv = false;        // Schalter Heizmodell (SET_MODELL)
  uint8_t etaLaeufe = 0;           // Zahl gelernter Läufe, auf der die Schätzung beruht (0 = nur gemessen)
  bool ungeluefet = false;         // Merker "Sauna ungelüftet"
  uint8_t letzterGang = 2;         // zuletzt bis BETRIEBSBEREIT gekommener Gang: 1 Heiß, 2 Feucht (Vorgabe; überlebt Programmende und Neustart)
  uint8_t fehler = 0;              // ERR_*
  bool tuerSensor = false;         // Türsensor vorhanden (sonst ist tuerOffen unbekannt)
  bool tuerBekannt = false;        // Sensor vorhanden und Zustand bekannt (sonst ist tuerOffen false)
  bool tuerOffen = false;
  bool ofen = false, verdampfer = false, luefter = false;
  bool heiztOfen = false, heiztVerdampfer = false;   // Heizbits der LE (Anzeige: Symbol gefüllt)
  bool licht = false;              // Saunalicht (LE; kurz nach einem Befehl der gewünschte Zustand)
  bool zeitAn = false;             // Zeitstart scharf
  uint8_t zeitProg = 1;            // 1 Heiß, 2 Feucht
  uint16_t zeitMin = 18 * 60;      // Zielzeit (Minuten seit Mitternacht)
  uint16_t zeitStartMin = 0xFFFF;  // errechnete Startzeit (Minuten seit Mitternacht), 0xFFFF unbekannt/aus
  bool zeitAuto = false;           // das laufende Programm wurde vom Zeitstart gestartet (Flag für Benachrichtigungen); fällt mit dem Programmende
  uint8_t zeitErg = 0;             // ZE_*: Ergebnis des letzten Versuchs
  SyncState sync = SyncState::OK;  // Leistungseinheit hat den letzten Befehl noch nicht umgesetzt (Anzeige: blinkendes Licht in der Statusleiste)
  bool leerlaufAus = false;        // die Sauna hat sich selbst ausgeschaltet, weil niemand die Tür geöffnet hat (bis zum nächsten Start)
};

}  // namespace sauna
