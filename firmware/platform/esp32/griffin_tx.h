#pragma once
#include "config.h"
#include "telegram.h"
#include "values.h"
class IBusPort;
class TxGate;

// Schreibmodus der echten Anlage: GriffinPlant gibt das Soll des Controllers an diesen Adapter;
// der Bus-Task sendet daraus über GriffinDriver und ausschließlich über TxGate. Nur mit FEATURE_LIVE und Build-Flag SAUNA_TX_BUILD_ALLOWED.
// Start immer im Empfang; der Laufzeitschalter (`live an|aus`, POST /live) ist nie persistent. Ohne ruhigen Bus (6 s ohne Bedienteil-Telegramm)
// wird nicht gesendet; jedes fremde Telegramm beendet die Sitzung sofort und schaltet den Schreibmodus aus.
#if FEATURE_LIVE
#include <freertos/FreeRTOS.h>
#include "live_session.h"

// Dünner Adapter um sauna::LiveSession (Zustandsautomat, host-getestet in test/test_live): Übergabe zwischen den Tasks und Log.
class GriffinTx : public sauna::ILinkSink {
 public:
  void begin(IBusPort& bus, TxGate& gate);
  // control-Task (ILinkSink): Soll des Controllers; wird im Bus-Task übernommen
  void setDesired(const sauna::PlantCommand& c, uint32_t nowMs) override;
  bool sending() const override { return phase_ == sauna::LiveSession::AKTIV; }
  bool linkOk() const override { return ok_; }
  // beliebiger Task: Schreibmodus ein/aus
  void request(bool live) { req_ = live ? 1 : 2; }
  // Bus-Task
  void onTelegram(const Telegram& t, const PlantValues& v);
  void tick();
  bool active() const { return phase_ != sauna::LiveSession::AUS; }   // wartet oder sendet: andere Sender (tx ...) müssen schweigen
  void statusText(char* out, size_t n) const;

 private:
  sauna::LiveSession* s_ = nullptr;          // nur im Bus-Task benutzt
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  sauna::PlantCommand pend_;
  uint32_t pendMs_ = 0;
  bool pendNew_ = false;
  volatile uint8_t req_ = 0;
  // Abbild für andere Tasks (control: sending/linkOk, net: statusText), nach jedem tick geschrieben
  volatile sauna::LiveSession::Phase phase_ = sauna::LiveSession::AUS;
  volatile bool ok_ = false;
  volatile uint8_t arm_ = 0;
  volatile uint32_t sent_ = 0, answered_ = 0;
};

GriffinTx& griffinTx();
inline bool liveActive() { return griffinTx().active(); }
inline void liveRequest(bool on) { griffinTx().request(on); }
inline void liveOnTelegram(const Telegram& t, const PlantValues& v) { griffinTx().onTelegram(t, v); }
inline void liveTick() { griffinTx().tick(); }
#else
inline bool liveActive() { return false; }
inline void liveRequest(bool) {}
inline void liveOnTelegram(const Telegram&, const PlantValues&) {}
inline void liveTick() {}
#endif

// Betriebsart der Anlage, eine Quelle für Log, /state, /ui und MQTT: Simulation, Schreibmodus aktiv (wartet oder sendet) oder nur Beobachtung.
// mqtt: englische Werte des MQTT-Vertrags (docs/de/mqtt.md, status/plant).
inline const char* plantModeText(bool sim, bool mqtt = false) {
  if (sim) return "sim";
  if (liveActive()) return "bus-live";
  return mqtt ? "bus-observation" : "bus-beobachtung";
}
