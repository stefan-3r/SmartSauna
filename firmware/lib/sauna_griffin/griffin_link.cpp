#include "griffin_link.h"
#include <stdio.h>
#include <string.h>
#include "values.h"

namespace sauna {

void GriffinLink::begin(int64_t now) {
  st_ = LinkState::ANMELDUNG; stop_ = LinkStop::KEINE; ok_ = true; waiting_ = false;   // ok_: Gnadenfrist bis zur ersten Antwort (12 s)
  nextUs_ = now; startUs_ = now; lastAnswerUs_ = now; cycleStartUs_ = 0;
  slot_ = 0; slotsB7_ = 0; misses_ = 0; relogins_ = 0; qHead_ = 0; qN_ = 0; sollDue_ = cfg_.sollEveryCycles > 0; cycles_ = 0;
  winStartUs_ = now; winCount_ = 0;
}

void GriffinLink::end(LinkStop why) {
  if (st_ == LinkState::AUS || st_ == LinkState::BEENDET) return;
  st_ = why == LinkStop::BEFEHL ? LinkState::AUS : LinkState::BEENDET;
  stop_ = why; ok_ = false; waiting_ = false; qN_ = 0;
}

bool GriffinLink::enqueue(const LinkTx* c, int n, bool aus, int64_t now) {
  if (!active() || n <= 0 || qN_ + n > QUEUE) { rejected_ += n > 0 ? n : 0; return false; }
  if (!aus && cfg_.cmdBudget > 0) {
    if (now - winStartUs_ > cfg_.cmdWindowUs) { winStartUs_ = now; winCount_ = 0; }
    if (winCount_ + n > cfg_.cmdBudget) { rejected_ += n; return false; }
    winCount_ += n;
  }
  for (int i = 0; i < n; i++) q_[(qHead_ + qN_++) % QUEUE] = c[i];
  return true;
}

void GriffinLink::send(LinkTx& out, uint8_t code, uint8_t d, uint8_t n, const char* name, int64_t now) {
  out.p[0] = code; out.p[1] = d; out.m = n;
  snprintf(out.name, sizeof out.name, "%s", name);
  waiting_ = true; waitCode_ = code; sentUs_ = now; sent_++;
}

void GriffinLink::lost(int64_t now) {
  ok_ = false; waiting_ = false; qN_ = 0;   // vorgemerkte Befehle gelten nicht mehr: der Planer ermittelt sie nach der Anmeldung neu
  if (++relogins_ > cfg_.maxRelogins) { end(LinkStop::VERLOREN); return; }
  st_ = LinkState::WARTE_NEU; nextUs_ = now + cfg_.reloginWaitUs;
}

bool GriffinLink::poll(int64_t now, LinkTx& out) {
  if (!active()) return false;
  if (waiting_ && now - sentUs_ > cfg_.answerUs) waiting_ = false;
  if (cfg_.maxSessionUs && now - startUs_ > cfg_.maxSessionUs) { end(LinkStop::ZEITLIMIT); return false; }
  if (now < nextUs_) return false;
  switch (st_) {
    case LinkState::WARTE_NEU:
      st_ = LinkState::ANMELDUNG; cycleStartUs_ = 0; lastAnswerUs_ = now; slot_ = 0; slotsB7_ = 0; misses_ = 0; sollDue_ = cfg_.sollEveryCycles > 0; cycles_ = 0;
      /* fallthrough */
    case LinkState::ANMELDUNG:
      send(out, code::ANMELDUNG, 0x01, 2, "Anmeldung", now); st_ = LinkState::ANMELDUNG2; nextUs_ = now + cfg_.slotUs; return true;
    case LinkState::ANMELDUNG2:
      send(out, code::ANMELDUNG2, 0x03, 2, "Anmeldung 2", now); st_ = LinkState::RASTER; slot_ = 0; nextUs_ = now + cfg_.loginPauseUs; return true;
    default: break;
  }
  // RASTER
  nextUs_ += cfg_.slotUs; if (nextUs_ < now) nextUs_ = now + cfg_.slotUs;
  if (slot_ == 0) {   // Zyklusbeginn: wurde im letzten Zyklus etwas beantwortet?
    if (cycleStartUs_ && lastAnswerUs_ < cycleStartUs_) { if (++misses_ >= cfg_.maxMisses) { lost(now); return false; } }
    else if (cycleStartUs_) misses_ = 0;
    cycleStartUs_ = now;
    if (cfg_.sollEveryCycles > 0 && ++cycles_ % cfg_.sollEveryCycles == 0) sollDue_ = true;
  }
  if (ok_ && now - lastAnswerUs_ > 2 * cfg_.slots * cfg_.slotUs) ok_ = false;
  slotsB7_++;
  bool sendNow = true;
  if (slot_ == 0) send(out, code::Q_STATUS, 0, 1, "64", now);
  else if (slot_ == 1) send(out, code::Q_IST, 0, 1, "65", now);
  else if (slot_ == 2) send(out, code::Q_NACHLAUF, 0, 1, "25", now);
  else if (sollDue_ && slot_ >= 3 && slot_ <= 6) {   // 23 Ofen, 51 Verdampfer, 29 Soll-Temperatur, 53 Soll-Feuchte (Reihenfolge wie das Bedienteil)
    static const uint8_t Q[4] = {code::Q_OFEN, code::Q_VERD, code::Q_SOLL_T, code::Q_SOLL_H};
    static const char* const N[4] = {"23", "51", "29", "53"};
    send(out, Q[slot_ - 3], 0, 1, N[slot_ - 3], now);
    if (slot_ == 6) sollDue_ = false;
  }
  else if (slotsB7_ >= cfg_.slotsB7 && !qN_) { slotsB7_ = 0; send(out, code::Q_B7, 0, 1, "B7", now); }
  else if (qN_) {
    out = q_[qHead_]; qHead_ = (qHead_ + 1) % QUEUE; qN_--;
    waiting_ = true; waitCode_ = out.p[0]; sentUs_ = now; sent_++;
  } else sendNow = false;
  slot_ = (slot_ + 1) % cfg_.slots;
  return sendNow;
}

void GriffinLink::onTelegram(const Telegram& t, int64_t now) {
  if (!active()) return;
  if (t.a.len > 0 && !t.own && t.crc_a == 1) { end(LinkStop::FREMDER_SENDER); return; }   // Bedienteil oder anderer Sender aktiv
  if (!t.own || !waiting_ || t.crc_b != 1 || t.b.code() != waitCode_) return;
  waiting_ = false; answered_++; lastAnswerUs_ = now; ok_ = true;
  if (st_ == LinkState::RASTER) relogins_ = 0;
}

}  // namespace sauna
