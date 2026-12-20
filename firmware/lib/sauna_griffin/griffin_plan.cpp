#include "griffin_plan.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace sauna {

LinkTx mkCmd(const char* name, std::initializer_list<uint8_t> payload) {
  LinkTx c;
  for (uint8_t b : payload) if (c.m < sizeof c.p) c.p[c.m++] = b;
  snprintf(c.name, sizeof c.name, "%s", name);
  return c;
}

static void put(PlanOut& o, const LinkTx& c) { if (o.n < 8) o.cmd[o.n++] = c; }
static uint8_t lo(int v) { return (uint8_t)(v & 0xFF); }
static uint8_t hi(int v) { return (uint8_t)((v >> 8) & 0xFF); }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

void seqOfenEin(PlanOut& o, float tSoll, float hSoll, uint16_t dauerMin, uint16_t nachlaufSek) {   // Folge aus Mitschnitt sauna5 (protocol.md 36), Nachlaufzeit statt fest 45 min (protocol.md 41)
  int tv = clampi((int)lroundf(tSoll * 10.0f), 400, 1100), ds = clampi(dauerMin, 1, 360) * 60;
  bool feucht = hSoll > 0;
  o.n = 0; o.aus = false;
  if (feucht) put(o, mkCmd("Soll-Feuchte", {code::FEUCHTE, (uint8_t)clampi((int)lroundf(hSoll), 20, 100)}));
  put(o, mkCmd("Soll-Temperatur", {code::TEMP, lo(tv), hi(tv)}));
  put(o, mkCmd("Dauer", {code::DAUER, lo(ds), hi(ds)}));
  put(o, mkCmd("Ofen ein", {code::OFEN, 0x01}));
  if (feucht) put(o, mkCmd("Verdampfer an", {code::VERDAMPFER, 0x01}));
  put(o, mkCmd("Nachlaufzeit", {code::NACHLAUFZEIT, 0, 0, 0, 0, lo(nachlaufSek), hi(nachlaufSek)}));
  put(o, mkCmd("Zusatz 96", {code::ZUSATZ_96, 0, 0, 0x01}));
}

void seqAus(PlanOut& o, bool verdampfer, bool nachlaufEnde) {   // wie das Griffin: 22 00, dann 1E 00 00 (protocol.md 34); Verdampfer zusätzlich 50 00
  o.n = 0; o.aus = true;
  put(o, mkCmd("Ofen aus", {code::OFEN, 0x00}));
  put(o, mkCmd("Dauer 0", {code::DAUER, 0, 0}));
  if (verdampfer) put(o, mkCmd("Verdampfer aus", {code::VERDAMPFER, 0x00}));
  if (nachlaufEnde) put(o, mkCmd("Nachlauf aus", {code::NACHLAUF_AUS}));
}

const char* actionName(Action a) {
  static const char* const N[] = {"", "ofen ein", "nachlauf start", "nachlauf start aus", "aus", "nachlauf aus", "wasser quittung", "verdampfer an",
                                  "verdampfer aus", "temp", "feuchte", "dauer", "luefter"};
  static_assert(sizeof N / sizeof N[0] == (size_t)Action::LUEFTER + 1, "actionName: Tabelle passt nicht zu Action");
  return (size_t)a < sizeof N / sizeof N[0] ? N[(size_t)a] : "?";
}

bool GriffinPlanner::act(PlanOut& out, Action a, uint32_t nowMs, bool aus) {
  if (have_ && action_ == a) retries_++; else retries_ = 1;
  if (!aus && retries_ > cfg_.maxRetries) { fail(a); return false; }   // wirkt nicht: diese Aktion aufgeben, bis sich der Sollwert ändert
  action_ = a;
  out.aus = aus; have_ = true; lastMs_ = nowMs;
  return true;
}

bool GriffinPlanner::step(const PlantCommand& want, const LeState& le, uint32_t nowMs, PlanOut& out) {
  out.n = 0; out.aus = false;
  if (!wantSet_ || want != lastWant_) {
    if (!wantSet_) quitDone_ = want.wasserQuit;   // eine alte Bestätigung nach Neustart/Neuanmeldung nicht nachholen
    bool nurLuefter = wantSet_ && want.mode == lastWant_.mode && want.tSoll == lastWant_.tSoll && want.hSoll == lastWant_.hSoll;   // Lüfter an/aus öffnet die anderen Sperren nicht
    if (!wantSet_ || want.mode != lastWant_.mode) ofenSeen_ = false;
    lastWant_ = want; wantSet_ = true; retries_ = 0; nachlaufTries_ = 0; have_ = false;
    if (nurLuefter) unfail(Action::LUEFTER); else nFailed_ = 0;
  }
  if (!le.known) return false;
  // Nachlauf-Start (Ofen ein, dann gleich aus): sobald die LE "Ofen an" meldet, ohne Pause wieder aus; die Pause gilt nur, solange der Status noch fehlt
  bool nachlaufAus = want.mode == PlantMode::LUEFTEN && action_ == Action::NACHLAUF_START && le.ofen();
  if (have_ && !nachlaufAus && nowMs - lastMs_ < cfg_.settleMs) return false;

  bool heizen = want.mode == PlantMode::HEIZEN, lueften = want.mode == PlantMode::LUEFTEN;
  if (!heizen || !le.ofen()) quitDone_ = want.wasserQuit;   // ohne laufenden Ofen gibt es nichts zu quittieren (Ofen ein startet den Verdampfer ohnehin neu)
  if (heizen && le.ofen()) ofenSeen_ = true;
  if (lueften) {   // Nachlauf gezielt starten: Ofen ein mit Nachlaufzeit = Lüftungsdauer, sobald der Status "ein" da ist wieder aus -> die LE geht in den Nachlauf (protocol.md 35, 41)
    if (le.nachlauf()) { retries_ = 0; nachlaufTries_ = 0; have_ = false; action_ = Action::KEINE; return false; }   // läuft
    if (!le.ofen()) {
      if (nachlaufTries_ >= cfg_.maxRetries) {   // die LE geht nach Ofen ein/aus nicht in den Nachlauf: aufgeben statt ewig zu schalten (Ein und Aus wechseln sich ab, der Zähler von act greift dort nicht)
        fail(Action::NACHLAUF_START); return false;
      }
      float t = fminf(fmaxf(want.tSoll, 40.0f), 110.0f);
      seqOfenEin(out, t, 0, (uint16_t)clampi((int)want.dauerMin, 1, 5), (uint16_t)(clampi((int)want.dauerMin, 1, 360) * 60));   // kurze Dauer: wir schalten gleich wieder aus; Nachlauf so lang wie die Lüftung
      if (!act(out, Action::NACHLAUF_START, nowMs, false)) { out.n = 0; return false; }
      nachlaufTries_++;
      sentT_ = t; sentH_ = 0;
      return true;
    }
    seqAus(out, false, false);                       // Ofen ist ein: aus, ohne 8C, der Nachlauf soll laufen
    return act(out, Action::NACHLAUF_START_AUS, nowMs, true);
  }
  if (!heizen) {
    if (le.ofen() || le.verdampfer()) {
      seqAus(out, le.verdampfer(), cfg_.nachlaufBeenden); sentT_ = sentH_ = NAN;
      return act(out, Action::AUS, nowMs, true);
    }
    if (cfg_.nachlaufBeenden && le.nachlauf() && !want.luefter) {
      out.n = 0; put(out, mkCmd("Nachlauf aus", {code::NACHLAUF_AUS}));
      return act(out, Action::NACHLAUF_AUS, nowMs, true);
    }
  } else {
    float t = fminf(fmaxf(want.tSoll, 40.0f), 110.0f);   // Grenzen der getesteten Sollwerte (protocol.md 34)
    float h = want.hSoll > 0 ? fminf(fmaxf(want.hSoll, 20.0f), 100.0f) : 0;
    int dauer = clampi((int)lroundf(want.dauerMin), 1, cfg_.dauerMinMax);
    int tv = (int)lroundf(t * 10.0f);
    if (!le.ofen()) {
      if (ofenSeen_ || blocked(Action::OFEN_EIN)) return false;   // LE hat das Programm selbst beendet (Dauerende, Schutzabschaltung, Netz aus/ein): nicht wieder einschalten, der Controller zieht nach
      seqOfenEin(out, t, h, (uint16_t)dauer);
      if (!act(out, Action::OFEN_EIN, nowMs, false)) { out.n = 0; return false; }
      sentT_ = t; sentH_ = h;
      return true;
    }
    if (want.wasserQuit != quitDone_) {   // Nutzer: "Wasser aufgefüllt". Wie am Bedienteil Verdampfer aus (quittiert den Alarm, protocol.md 37) und wieder ein, genau einmal
      quitDone_ = want.wasserQuit;
      if (h > 0) {
        if (le.verdampfer()) put(out, mkCmd("Verdampfer aus", {code::VERDAMPFER, 0x00}));
        put(out, mkCmd("Soll-Feuchte", {code::FEUCHTE, (uint8_t)lroundf(h)}));
        put(out, mkCmd("Soll-Temperatur", {code::TEMP, lo(tv), hi(tv)}));
        put(out, mkCmd("Verdampfer an", {code::VERDAMPFER, 0x01}));
        act(out, Action::WASSER_QUITTUNG, nowMs, false);
        sentT_ = t; sentH_ = h;
        return true;
      }
    }
    if (h > 0 && !le.verdampfer() && !blocked(Action::VERDAMPFER_AN)) {   // Wasseralarm allein ist kein Grund: die LE hat das Schaltbit nicht geändert
      put(out, mkCmd("Soll-Feuchte", {code::FEUCHTE, (uint8_t)lroundf(h)}));
      put(out, mkCmd("Soll-Temperatur", {code::TEMP, lo(tv), hi(tv)}));
      put(out, mkCmd("Verdampfer an", {code::VERDAMPFER, 0x01}));
      if (!act(out, Action::VERDAMPFER_AN, nowMs, false)) { out.n = 0; return false; }
      sentT_ = t; sentH_ = h;
      return true;
    }
    if (h == 0 && le.verdampfer() && !blocked(Action::VERDAMPFER_AUS)) {
      put(out, mkCmd("Verdampfer aus", {code::VERDAMPFER, 0x00}));
      sentH_ = 0;
      return act(out, Action::VERDAMPFER_AUS, nowMs, true);
    }
    if ((isnan(sentT_) || fabsf(t - sentT_) > 0.05f) && !blocked(Action::TEMP)) {
      put(out, mkCmd("Soll-Temperatur", {code::TEMP, lo(tv), hi(tv)}));
      if (!act(out, Action::TEMP, nowMs, false)) { out.n = 0; return false; }
      sentT_ = t;
      return true;
    }
    if (h > 0 && (isnan(sentH_) || fabsf(h - sentH_) > 0.5f) && !blocked(Action::FEUCHTE)) {   // nach jeder Feuchteänderung erneut 28 (protokoll-stand 3)
      put(out, mkCmd("Soll-Feuchte", {code::FEUCHTE, (uint8_t)lroundf(h)}));
      put(out, mkCmd("Soll-Temperatur", {code::TEMP, lo(tv), hi(tv)}));
      if (!act(out, Action::FEUCHTE, nowMs, false)) { out.n = 0; return false; }
      sentH_ = h;
      return true;
    }
    if (!isnan(le.restMin) && fabsf(le.restMin - (float)dauer) > cfg_.dauerToleranzMin && !blocked(Action::DAUER)) {
      int ds = dauer * 60;
      put(out, mkCmd("Dauer", {code::DAUER, lo(ds), hi(ds)}));
      if (!act(out, Action::DAUER, nowMs, false)) { out.n = 0; return false; }
      return true;
    }
  }
  if (want.luefter != le.luefter() && !blocked(Action::LUEFTER)) {
    put(out, mkCmd(want.luefter ? "Lüfter an" : "Lüfter aus", {code::LUEFTER, (uint8_t)(want.luefter ? 1 : 0)}));
    return act(out, Action::LUEFTER, nowMs, !want.luefter);
  }
  retries_ = 0; have_ = false; action_ = Action::KEINE;   // alles stimmt überein
  return false;
}

}  // namespace sauna
