#include "griffin_driver.h"

namespace sauna {

void GriffinDriver::onTelegram(const Telegram& t, int64_t nowUs) {
  if (firstUs_ < 0) firstUs_ = nowUs;
  if (t.a.len > 0 && !t.own && t.crc_a == 1) lastForeignUs_ = nowUs;   // Bedienteil (oder anderer Sender) aktiv
  link_.onTelegram(t, nowUs);
}

ArmResult GriffinDriver::arm(int64_t nowUs, bool resume) {
  if (firstUs_ < 0) firstUs_ = nowUs;
  if (nowUs - firstUs_ < cfg_.quietUs) return ArmResult::ZU_FRUEH;
  if (lastForeignUs_ >= 0 && nowUs - lastForeignUs_ < cfg_.quietUs) return ArmResult::BEDIENTEIL_AKTIV;
  plan_.reset();
  link_.begin(nowUs);
  // Beim ersten Start gilt ein laufendes Programm sofort (der Controller hat es übernommen), sonst ruht die Sitzung bis zum ersten neuen Befehl. Nach einem Verbindungsverlust (resume)
  // immer ruhen: die LE kann in der Zeit ausgeschaltet oder neu gestartet worden sein, dann darf der Planer das alte Programm nicht von selbst wieder einschalten.
  idle_ = resume || !haveWant_ || want_.mode == PlantMode::AUS;
  return ArmResult::OK;
}

void GriffinDriver::disarm() { link_.end(LinkStop::BEFEHL); plan_.reset(); }

LeState GriffinDriver::leState(uint32_t nowMs) const {
  LeState s;
  auto fresh = [&](const Val& x) { return x.valid() && (uint32_t)(nowMs - x.ms) <= cfg_.valuesFreshMs; };
  if (fresh(v_.statusByte)) { s.known = true; s.sw = (uint8_t)v_.statusByte.v; }
  if (fresh(v_.restMin)) s.restMin = v_.restMin.v;
  if (fresh(v_.wasserByte)) s.wasserAlarm = wasserLeerB3((uint8_t)v_.wasserByte.v);
  return s;
}

bool GriffinDriver::poll(int64_t nowUs, uint32_t nowMs, LinkTx& out) {
  if (firstUs_ < 0) firstUs_ = nowUs;
  if (!link_.active()) return false;
  if (haveWant_ && !idle_ && link_.inRaster() && link_.sessionOk() && !link_.queued()) {
    PlantCommand w = want_;
    if (w.mode != PlantMode::AUS) {   // verbleibende Dauer ab jetzt, mindestens 1 min (die LE beendet danach selbst)
      uint32_t el = (uint32_t)(nowMs - wantAtMs_) / 60000u;
      w.dauerMin = w.dauerMin > el ? (uint16_t)(w.dauerMin - el) : 1;
    }
    PlanOut po;
    if (plan_.step(w, leState(nowMs), nowMs, po)) link_.enqueue(po.cmd, po.n, po.aus, nowUs);
  }
  return link_.poll(nowUs, out);
}

}  // namespace sauna
