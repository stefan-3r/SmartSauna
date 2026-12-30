#pragma once
#include "eta.h"
#include "types.h"

// Simulierte Leistungseinheit und Sensoren für PC-Tests und den späteren Simulator (kein Teil der ESP32-Firmware).
// Einfaches Heizmodell: Ofen heizt mit fester Rate bis zum Soll, sonst Abkühlen zum Umgebungswert. Alle Zahlen sind Annahmen.
namespace sauna {

class SimPlant : public IPlant {
 public:
  float t = 20.0f, h = 30.0f;
  float tAmb = 20.0f, hAmb = 30.0f;
  float heatPerSec = 0.05f, humPerSec = 0.03f, coolRate = 0.0005f;   // °C/s, %/s, 1/s
  bool busUp = true, waterEmpty = false;
  bool nachlauf = false;      // LE im Nachlauf (Neustart-Test der Übernahme)
  float nachlaufMin = NAN;
  SyncState sync = SyncState::OK;   // Tests: Abgleich mit der LE vorgeben (die Simulation setzt Befehle sofort um)
  PlantCommand cmd;
  bool licht = false;
  int commandCount = 0;

  PlantStatus status() override {
    PlantStatus s;
    s.valid = busUp;
    s.tIst = t; s.hIst = h;
    s.ofen = ofen_; s.verdampfer = verd_; s.luefter = cmd.luefter;
    s.licht = licht;
    s.heiztOfen = ofen_; s.heiztVerdampfer = verd_;   // Sim: an = heizt
    s.wasserLeer = waterEmpty;
    s.nachlauf = nachlauf; s.nachlaufMin = nachlaufMin;
    s.sync = sync;
    return s;
  }
  void command(const PlantCommand& c) override {
    if (c.lichtNr != cmd.lichtNr) licht = c.licht;
    cmd = c; commandCount++;
  }

  void advance(uint32_t dtMs) {
    float dt = dtMs / 1000.0f;
    ofen_ = cmd.mode != PlantMode::AUS && t < cmd.tSoll;
    verd_ = cmd.mode == PlantMode::HEIZEN && cmd.hSoll > 0 && h < cmd.hSoll && !waterEmpty;
    if (ofen_) t += heatPerSec * dt; else t -= coolRate * (t - tAmb) * dt;
    if (verd_) h += humPerSec * dt; else h -= coolRate * (h - hAmb) * dt;
  }

 private:
  bool ofen_ = false, verd_ = false;
};

class SimSensors : public ISensors {
 public:
  bool present = false, open = false, known = true;
  bool doorPresent() override { return present; }
  bool doorOpen() override { return open; }
  bool doorKnown() override { return known; }
};

class MemStorage : public IStorage {
 public:
  bool value = false;
  int saves = 0;
  bool loadUngeluefet() override { return value; }
  void saveUngeluefet(bool v) override { value = v; saves++; }
  bool modellAktiv = false;
  bool loadModellAktiv() override { return modellAktiv; }
  void saveModellAktiv(bool v) override { modellAktiv = v; }
  EtaModel eta;
  bool hasEta = false;
  int etaSaves = 0;
  bool loadEta(EtaModel& m) override { if (hasEta) m = eta; return hasEta; }
  void saveEta(const EtaModel& m) override { eta = m; hasEta = true; etaSaves++; }
  ZeitStart zeit;
  bool hasZeit = false;
  int zeitSaves = 0;
  bool loadZeitStart(ZeitStart& z) override { if (hasZeit) z = zeit; return hasZeit; }
  void saveZeitStart(const ZeitStart& z) override { zeit = z; hasZeit = true; zeitSaves++; }
  uint8_t gang = 2;
  int gangSaves = 0;
  uint8_t loadLetzterGang() override { return gang; }
  void saveLetzterGang(uint8_t g) override { gang = g; gangSaves++; }
};

}  // namespace sauna
