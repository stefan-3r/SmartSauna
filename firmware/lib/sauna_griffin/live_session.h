#pragma once
#include <stdint.h>
#include "griffin_driver.h"
#include "ibus_port.h"
#include "tx_gate.h"

// Schreibmodus der echten Anlage als reiner Zustandsautomat (SAFETY.md, docs/de/sicherheit.md): AUS -> WARTET -> AKTIV.
// WARTET: jede Sekunde GriffinDriver::arm (Bus LIVE_QUIET_MS ohne Bedienteil), dann TxGate freigeben. AKTIV: senden, was der Driver liefert,
// ausschließlich über TxGate. Endet die Sitzung (fremder Sender, Sendefehler, LE antwortet nicht), wird die Freigabe sofort zurückgenommen;
// nur bei verlorener Verbindung und mit Autostart folgt nach retryUs eine Wiederanmeldung, die ruht, bis sich das Soll ändert.
// Rein, ohne Arduino/FreeRTOS: Zeit kommt als Parameter, Log über eine Funktion. Der ESP32-Adapter (platform/esp32/griffin_tx.*) ruft alles im Bus-Task auf.
namespace sauna {

struct LiveConfig {
  bool autostart = false;            // Wiederanmeldung nach Verbindungsverlust (FEATURE_LIVE_AUTOSTART)
  int64_t retryUs = 30000000;        // Wartezeit bis zur Wiederanmeldung
  int64_t armEveryUs = 1000000;      // Abstand der Freigabeversuche im Zustand WARTET
  int leadUs = 150, postUs = 150;    // Ruhepegel vor dem ersten Startbit / nach dem letzten Stoppbit (UartBusPort::setTxTiming)
};

class LiveSession {
 public:
  enum Phase : uint8_t { AUS, WARTET, AKTIV };
  typedef void (*LogFn)(const char* line);   // eine Zeile ohne "# " und ohne Zeilenende

  LiveSession(IBusPort& bus, TxGate& gate, const LiveConfig& c = LiveConfig(), const DriverConfig& d = DriverConfig())
      : cfg_(c), drv_(d), bus_(bus), gate_(gate) {}
  void setLog(LogFn f) { log_ = f; }

  void request(bool on, int64_t nowUs);                                   // Handschalter live an/aus (nie persistent)
  void setDesired(const PlantCommand& c, uint32_t nowMs) { drv_.setDesired(c, nowMs); }
  void onTelegram(const Telegram& t, const PlantValues& v, int64_t nowUs, uint32_t nowMs) { drv_.onValues(v, nowMs); drv_.onTelegram(t, nowUs); }
  void tick(int64_t nowUs, uint32_t nowMs);

  Phase phase() const { return phase_; }
  bool sessionOk() const { return ok_; }
  uint32_t sent() const { return sent_; }
  uint32_t answered() const { return answered_; }
  ArmResult lastArm() const { return arm_; }
  LinkStop lastStop() const { return stop_; }
  bool retryPending() const { return retry_; }
  const GriffinDriver& driver() const { return drv_; }

  static const char* phaseText(Phase p);
  static const char* armText(ArmResult r);
  static const char* stopText(LinkStop s);

 private:
  void stop(const char* why);
  void log(const char* fmt, ...);

  LiveConfig cfg_;
  GriffinDriver drv_;
  IBusPort& bus_;
  TxGate& gate_;
  LogFn log_ = nullptr;
  Phase phase_ = AUS;
  bool ok_ = false;
  ArmResult arm_ = ArmResult::OK;
  LinkStop stop_ = LinkStop::KEINE;
  uint32_t sent_ = 0, answered_ = 0;
  int64_t lastTryUs_ = 0;
  bool retry_ = false, resume_ = false;
  int64_t retryAtUs_ = 0;
};

}  // namespace sauna
