#pragma once
#include <stdint.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include "griffin_link.h"
#include "types.h"
#include "values.h"

// PlantCommand (Soll) gegen den Zustand der Leistungseinheit (Schaltbyte, Restdauer) abgleichen und daraus Befehlsfolgen bauen
// (Folgen wie das Griffin, docs/de/protokoll.md). Rein, ohne Arduino. Der Planer arbeitet nach dem Soll-Ist-Prinzip: ein verlorener
// Befehl wird nach der Wartezeit erneut geplant, höchstens maxRetries Mal je Aktion, Abschaltbefehle unbegrenzt.
namespace sauna {

struct LeState {
  bool known = false;      // Schaltbyte frisch
  uint8_t sw = 0;          // Schaltbyte (Antwort auf 64, Byte 1)
  float restMin = NAN;     // Restdauer aus 65 in Minuten, NAN = unbekannt
  bool wasserAlarm = false;   // Antwort auf 64, Byte 3 Bit 0x20: Wasserbehälter leer (die LE heizt den Verdampfer nicht mehr: Schaltbit bleibt, Heizbit aus). Der Planer reagiert nicht selbst darauf
  bool ofen() const { return statusOfen(sw); }
  bool verdampfer() const { return statusVerdampfer(sw); }
  bool luefter() const { return statusLuefter(sw); }
  bool nachlauf() const { return statusNachlauf(sw); }
};

struct PlanOut {
  LinkTx cmd[8];
  int n = 0;
  bool aus = false;        // reiner Abschaltvorgang: zählt nicht gegen das Befehlsbudget
};

struct PlanConfig {
  uint32_t settleMs = 13000;      // nach einer Aktion so lange nichts Neues planen (zwei Abfragezyklen beobachten die Wirkung)
  int maxRetries = 3;             // je Aktion, danach failed bis sich der Sollwert ändert
  float dauerToleranzMin = 2.0f;  // Restdauer der LE weicht um mehr ab: 1E neu senden
  uint16_t dauerMinMax = 360;     // LE-Grenze
  bool nachlaufBeenden = true;    // im Soll AUS einen Nachlauf der LE mit 8C beenden
};

// Aktionen des Planers (je Aktion eigene Wiederholungszählung und Sperre nach maxRetries)
enum class Action : uint8_t { KEINE, OFEN_EIN, NACHLAUF_START, NACHLAUF_START_AUS, AUS, NACHLAUF_AUS, WASSER_QUITTUNG, VERDAMPFER_AN, VERDAMPFER_AUS, TEMP, FEUCHTE, DAUER, LUEFTER };
const char* actionName(Action a);   // Klartext für Log und Tests ("ofen ein", "nachlauf start", ...), KEINE = ""

class GriffinPlanner {
 public:
  explicit GriffinPlanner(const PlanConfig& c = PlanConfig()) : cfg_(c) {}

  // want.dauerMin = verbleibende Dauer ab jetzt (Minuten). Rückgabe true: out enthält eine Folge zum Senden.
  bool step(const PlantCommand& want, const LeState& le, uint32_t nowMs, PlanOut& out);
  void reset() { *this = GriffinPlanner(cfg_); }
  bool failed() const { return nFailed_ > 0; }     // mindestens eine Aktion ist nach maxRetries nicht wirksam geworden (nur diese sind gesperrt, bis sich das Soll ändert)
  const char* failedAction() const { return nFailed_ ? actionName(failedActs_[nFailed_ - 1]) : ""; }   // zuletzt gescheiterte Aktion
  const char* lastAction() const { return actionName(action_); }

 private:
  bool act(PlanOut& out, Action a, uint32_t nowMs, bool aus);
  bool blocked(Action a) const { for (int i = 0; i < nFailed_; i++) if (failedActs_[i] == a) return true; return false; }
  void unfail(Action a) { for (int i = 0; i < nFailed_; i++) if (failedActs_[i] == a) { for (int k = i; k + 1 < nFailed_; k++) failedActs_[k] = failedActs_[k + 1]; nFailed_--; return; } }
  void fail(Action a) { if (!blocked(a) && nFailed_ < MAX_FAILED) failedActs_[nFailed_++] = a; }
  PlanConfig cfg_;
  uint32_t lastMs_ = 0;
  static constexpr int MAX_FAILED = 8;
  bool have_ = false, ofenSeen_ = false;   // ofenSeen_: die LE hat in diesem Programm "Ofen ein" gemeldet; danach schaltet der Planer den Ofen nie wieder selbst ein (nur ein neues Programm nach Aus)
  int nFailed_ = 0;
  int retries_ = 0, nachlaufTries_ = 0;
  Action action_ = Action::KEINE;
  Action failedActs_[MAX_FAILED] = {};
  float sentT_ = NAN, sentH_ = NAN;
  PlantCommand lastWant_;
  bool wantSet_ = false;
  uint8_t quitDone_ = 0;   // zuletzt ausgeführte Bestätigung "Wasser aufgefüllt" (PlantCommand.wasserQuit); beim ersten Soll übernommen, nicht ausgeführt
};

// Bausteine (öffentlich für Tests)
LinkTx mkCmd(const char* name, std::initializer_list<uint8_t> payload);   // Code + Daten
void seqOfenEin(PlanOut& o, float tSoll, float hSoll, uint16_t dauerMin, uint16_t nachlaufSek = 0);   // 52 H, 28, 1E, 22 01, 50 01, 24 (Nachlaufzeit, 0 = kein Nachlauf), 96
void seqAus(PlanOut& o, bool verdampfer, bool nachlaufEnde = false);         // 22 00, 1E 00 00, ggf. 50 00, ggf. 8C (beendet den dabei startenden Nachlauf)

}  // namespace sauna
