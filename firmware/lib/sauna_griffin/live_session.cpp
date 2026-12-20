#include "live_session.h"
#include <stdarg.h>
#include <stdio.h>
#include "true_frame.h"

namespace sauna {

const char* LiveSession::phaseText(Phase p) {
  static const char* const P[] = {"aus", "wartet", "aktiv"};
  return p <= AKTIV ? P[p] : "?";
}

const char* LiveSession::armText(ArmResult r) {
  switch (r) {
    case ArmResult::OK: return "ok";
    case ArmResult::ZU_FRUEH: return "Bus noch nicht lange genug beobachtet";
    case ArmResult::BEDIENTEIL_AKTIV: return "Bedienteil aktiv";
  }
  return "?";
}

const char* LiveSession::stopText(LinkStop s) {
  switch (s) {
    case LinkStop::KEINE: return "-";
    case LinkStop::BEFEHL: return "Befehl";
    case LinkStop::FREMDER_SENDER: return "fremder Sender (Bedienteil aktiv)";
    case LinkStop::SENDEFEHLER: return "Sendefehler";
    case LinkStop::VERLOREN: return "Sitzung verloren (LE antwortet nicht)";
    case LinkStop::ZEITLIMIT: return "Zeitlimit";
  }
  return "-";
}

void LiveSession::log(const char* fmt, ...) {
  if (!log_) return;
  char b[160];
  va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
  log_(b);
}

void LiveSession::stop(const char* why) {
  if (drv_.sending()) drv_.disarm();
  gate_.setBedienteilAbgezogen(false);
  gate_.lock();
  phase_ = AUS; ok_ = false;
  log("live: AUS (%s), Freigabe zurückgenommen", why);
}

void LiveSession::request(bool on, int64_t nowUs) {
  (void)nowUs;
  if (on) {
    if (phase_ != AUS) return;
    if (!TxGate::buildAllowed) { log("live: Build ohne SAUNA_TX_BUILD_ALLOWED, Senden unmöglich"); return; }
    retry_ = false; resume_ = false; phase_ = WARTET; lastTryUs_ = 0; sent_ = 0; answered_ = 0; stop_ = LinkStop::KEINE;
    log("live: Schreibmodus angefordert, warte auf ruhigen Bus (%d s ohne Bedienteil)", (int)(drv_.config().quietUs / 1000000));
  } else {
    retry_ = false;
    if (phase_ != AUS) stop("ausgeschaltet");
  }
}

void LiveSession::tick(int64_t now, uint32_t ms) {
  if (cfg_.autostart && phase_ == AUS && retry_ && now >= retryAtUs_) {   // Verbindung war verloren (LE aus, Kabel ab): wieder anmelden, die Sitzung ruht dann bis zum geänderten Soll
    retry_ = false; resume_ = true; phase_ = WARTET; lastTryUs_ = 0;
    log("live: Verbindung wieder aufnehmen (Sitzung ruht, bis sich das Soll ändert)");
  }
  if (phase_ == AUS) return;

  if (phase_ == WARTET) {
    if (now - lastTryUs_ < cfg_.armEveryUs) return;
    lastTryUs_ = now;
    arm_ = drv_.arm(now, resume_);
    if (arm_ != ArmResult::OK) return;
    resume_ = false;
    if (!gate_.unlock()) { stop("Build gesperrt"); return; }
    gate_.setBedienteilAbgezogen(true);   // automatisch festgestellt: Bus war LIVE_QUIET_MS ohne Bedienteil
    phase_ = AKTIV;
    log("live: Sitzung gestartet (Anmeldung), %s", drv_.idle() ? "ruht bis zum ersten Befehl" : "Soll gilt sofort");
    return;
  }

  // AKTIV
  const GriffinLink& l = drv_.link();
  ok_ = l.sessionOk();
  sent_ = l.sent(); answered_ = l.answered();
  if (!l.active()) {
    stop_ = l.stop();
    stop(stopText(stop_));
    if (cfg_.autostart && stop_ == LinkStop::VERLOREN) { retry_ = true; retryAtUs_ = now + cfg_.retryUs; }   // nur bei verlorener Verbindung, nie nach fremdem Sender oder Sendefehler
    return;
  }
  LinkTx c;
  if (!drv_.poll(now, ms, c)) return;
  uint8_t f[24]; size_t n = tf::build(c.p, c.m, f, sizeof f);
  bus_.setTxTiming(cfg_.leadUs, cfg_.postUs, 0);
  TxResult r = n ? gate_.send(bus_, f, n) : TxResult::FEHLER;
  if (r != TxResult::OK) { drv_.sendFailed(); return; }   // stop im nächsten Tick
  if (c.p[0] != code::Q_STATUS && c.p[0] != code::Q_IST && c.p[0] != code::Q_NACHLAUF && c.p[0] != code::Q_B7) {
    char h[40]; size_t k = 0; h[0] = 0;
    for (uint8_t i = 0; i < c.m && k + 4 < sizeof h; i++) k += snprintf(h + k, sizeof h - k, "%s%02X", i ? " " : "", c.p[i]);
    log("live tx %s: %s", c.name, h);
  }
}

}  // namespace sauna
