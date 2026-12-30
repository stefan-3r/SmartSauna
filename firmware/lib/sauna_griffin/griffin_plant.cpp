#include "griffin_plant.h"

namespace sauna {

void GriffinPlant::command(const PlantCommand& c) {
  if (haveCmd_ && c != last_) {   // erste Meldung nach dem Start zählt nicht; gleiche Sollwerte (Wiederholung, Restzeitnachführung) auch nicht
    const uint32_t hold = (c.mode == PlantMode::AUS && last_.mode != PlantMode::AUS) ? holdAusMs : holdMs;
    holdUntilMs_ = now_ + hold;
  }
  haveCmd_ = true;
  last_ = c;
  if (sink_) sink_->setDesired(c, now_);   // Sollwert immer weiterreichen: wird die Sitzung später scharf, gilt der aktuelle
  if (!sink_ || !sink_->sending()) suppressed_++;
}

PlantStatus GriffinPlant::status() {
  PlantStatus s;
  bool tOk = fresh(v_.tIst, staleMs);
  s.valid = tOk;   // Bus lebt, solange frische Ist-Temperatur ankommt
  if (sink_ && sink_->sending() && !sink_->linkOk()) s.valid = false;   // Schreibmodus: LE antwortet nicht mehr -> Status ungültig (Busausfall)
  if (tOk) s.tIst = v_.tIst.v;
  if (fresh(v_.hIst, staleMs)) s.hIst = v_.hIst.v;
  if (fresh(v_.statusByte, switchStaleMs)) {
    uint8_t x = (uint8_t)v_.statusByte.v;
    s.ofen = statusOfen(x);
    s.verdampfer = statusVerdampfer(x);
    s.luefter = statusLuefter(x);
    s.licht = statusLicht(x);
    s.nachlauf = statusNachlauf(x);
    if (fresh(v_.heizByte, switchStaleMs)) {   // Heizbits zählen nur bei gesetztem Schaltbit (wie values_json)
      uint8_t x1 = (uint8_t)v_.heizByte.v;
      s.heiztOfen = s.ofen && heiztOfen(x1);
      s.heiztVerdampfer = s.verdampfer && heiztVerdampfer(x1);
    }
  }
  if (fresh(v_.restMin, staleMs)) s.restMin = v_.restMin.v;
  if (fresh(v_.nachlaufMin, staleMs)) s.nachlaufMin = v_.nachlaufMin.v;
  if (v_.tSoll.valid()) s.tSoll = v_.tSoll.v;   // nur wenn der Befehl auf dem Bus gesehen wurde (nach einem Neustart meist unbekannt)
  if (v_.hSoll.valid()) s.hSoll = v_.hSoll.v;
  s.wasserLeer = fresh(v_.wasserByte, switchStaleMs) && wasserLeerB3((uint8_t)v_.wasserByte.v);   // 64, Byte 3 Bit 0x20
  s.sync = syncState(s);
  return s;
}

// Soll (last_) gegen Ist der LE. Nur im Schreibmodus mit gültigem Bus; sonst kein Licht (Simulation, Beobachtung, Busausfall).
SyncState GriffinPlant::syncState(const PlantStatus& s) {
  if (!sink_ || !sink_->sending() || !s.valid) { pend_ = false; return SyncState::OK; }
  bool abweichung = false;
  switch (last_.mode) {
    case PlantMode::AUS: abweichung = s.ofen || s.verdampfer || s.nachlauf; break;
    case PlantMode::HEIZEN: abweichung = !s.ofen || ((last_.hSoll > 0) != s.verdampfer); break;
    case PlantMode::LUEFTEN: abweichung = !s.nachlauf; break;
  }
  if (!abweichung && (int32_t)(holdUntilMs_ - now_) <= 0) { pend_ = false; return SyncState::OK; }
  if (!pend_) { pend_ = true; pendSinceMs_ = now_; }
  return (uint32_t)(now_ - pendSinceMs_) > faultMs ? SyncState::GESTOERT : SyncState::AUSSTEHEND;
}

}  // namespace sauna
