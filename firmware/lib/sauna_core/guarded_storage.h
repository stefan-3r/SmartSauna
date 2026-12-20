#pragma once
#include "types.h"

namespace sauna {

// Dekorator um einen IStorage: Laden geht immer durch. Gesperrt (Simulation, DevTools `plant sim`) wird der Zustand des Controllers nicht gespeichert:
// Merker "ungelüftet", gelernte Aufheizzeiten, laufendes Programm, Zeitstart und zuletzt gelaufener Gang. Sonst verfälscht ein Simulationslauf die echten Werte
// (z. B. würde ein simulierter Heiß-Lauf den Gang und die gelernte Aufheizzeit ändern, ein simulierter Zeitstart den echten scharf lassen).
// Einstellungen (Programmwerte, Heizmodell-Schalter) bleiben schreibbar: sie sind eine ausdrückliche Wahl des Nutzers.
// Rein, ohne Arduino.
class GuardedStorage : public IStorage {
 public:
  explicit GuardedStorage(IStorage& inner) : in_(inner) {}
  void setBlocked(bool b) { blocked_ = b; }
  bool blocked() const { return blocked_; }
  uint32_t dropped() const { return dropped_; }   // verworfene Speicherungen (Diagnose, Tests)

  bool loadUngeluefet() override { return in_.loadUngeluefet(); }
  bool loadConfig(Config& c) override { return in_.loadConfig(c); }
  bool loadEta(EtaModel& m) override { return in_.loadEta(m); }
  bool loadModellAktiv() override { return in_.loadModellAktiv(); }
  bool loadProgram(ProgramMemo& m) override { return in_.loadProgram(m); }
  bool loadZeitStart(ZeitStart& z) override { return in_.loadZeitStart(z); }
  uint8_t loadLetzterGang() override { return in_.loadLetzterGang(); }

  // Zustand: gesperrt in der Simulation
  void saveUngeluefet(bool v) override { if (pass()) in_.saveUngeluefet(v); }
  void saveEta(const EtaModel& m) override { if (pass()) in_.saveEta(m); }
  void saveProgram(const ProgramMemo& m) override { if (pass()) in_.saveProgram(m); }
  void saveZeitStart(const ZeitStart& z) override { if (pass()) in_.saveZeitStart(z); }
  void saveLetzterGang(uint8_t g) override { if (pass()) in_.saveLetzterGang(g); }
  // Einstellungen: immer durchgereicht
  void saveConfig(const Config& c) override { in_.saveConfig(c); }
  void saveModellAktiv(bool v) override { in_.saveModellAktiv(v); }

 private:
  bool pass() { if (!blocked_) return true; dropped_++; return false; }
  IStorage& in_;
  bool blocked_ = false;
  uint32_t dropped_ = 0;
};

}  // namespace sauna
