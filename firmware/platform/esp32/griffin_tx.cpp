#include "griffin_tx.h"
#if FEATURE_LIVE
#include <Arduino.h>
#include "esp_timer.h"
#include "log.h"

using namespace sauna;

GriffinTx& griffinTx() { static GriffinTx g; return g; }

static void logLine(const char* s) { Con.printf("# %s\n", s); }

void GriffinTx::begin(IBusPort& bus, TxGate& gate) {
  LiveConfig c;
  c.autostart = FEATURE_LIVE_AUTOSTART != 0;   // Wiederanmeldung nach Verbindungsverlust nur mit Autostart
  static LiveSession s(bus, gate, c);
  s.setLog(logLine);
  s_ = &s;
}

void GriffinTx::setDesired(const PlantCommand& c, uint32_t nowMs) {
  portENTER_CRITICAL(&mux_); pend_ = c; pendMs_ = nowMs; pendNew_ = true; portEXIT_CRITICAL(&mux_);
}

void GriffinTx::onTelegram(const Telegram& t, const PlantValues& v) {
  if (s_) s_->onTelegram(t, v, esp_timer_get_time(), millis());   // merkt fremde Sender (Bedienteil) und wertet Antworten der LE aus
}

void GriffinTx::tick() {
  if (!s_) return;
  int64_t now = esp_timer_get_time();
  uint32_t ms = millis();
  if (pendNew_) {
    PlantCommand c; uint32_t m;
    portENTER_CRITICAL(&mux_); c = pend_; m = pendMs_; pendNew_ = false; portEXIT_CRITICAL(&mux_);
    s_->setDesired(c, m);
  }
  uint8_t rq = req_;
  if (rq) { req_ = 0; s_->request(rq == 1, now); }
  s_->tick(now, ms);
  phase_ = s_->phase(); ok_ = s_->sessionOk(); arm_ = (uint8_t)s_->lastArm();
  sent_ = s_->sent(); answered_ = s_->answered();
}

void GriffinTx::statusText(char* out, size_t n) const {
  snprintf(out, n, "live=%s sitzung=%s gesendet=%lu antworten=%lu arm=%s", LiveSession::phaseText(phase_), ok_ ? "ok" : "-", (unsigned long)sent_,
           (unsigned long)answered_, LiveSession::armText((ArmResult)arm_));
}
#endif
