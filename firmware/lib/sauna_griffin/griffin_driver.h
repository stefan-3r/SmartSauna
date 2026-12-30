#pragma once
#ifndef LIVE_QUIET_MS
#define LIVE_QUIET_MS 6000   // Ruhezeit ohne fremdes Bedienteil-Telegramm vor dem Senden (ms); 6 s für alle Envs, das Bedienteil sendet alle 0,5 s
#endif
#include <stdlib.h>
#include "griffin_link.h"
#include "griffin_plan.h"

// Schreibmodus der echten Anlage: Sitzung (GriffinLink) + Soll-Ist-Abgleich (GriffinPlanner) hinter einer schmalen Schnittstelle.
// Rein, ohne Arduino und ohne Bus: der Aufrufer (platform/esp32/griffin_tx.cpp, Bus-Task) liefert Telegramme, Werte und Zeit und sendet,
// was poll liefert, ausschließlich über TxGate. Start im Beobachten: ohne arm entsteht nie ein Sendewunsch.
namespace sauna {

// Schnittstelle von GriffinPlant zum Schreibweg (Implementierung: GriffinDriver direkt oder der thread-sichere ESP32-Adapter).
class ILinkSink {
 public:
  virtual ~ILinkSink() = default;
  virtual void setDesired(const PlantCommand& c, uint32_t nowMs) = 0;
  virtual bool sending() const = 0;   // Sitzung aktiv (Schreibmodus scharf)
  virtual bool linkOk() const = 0;    // LE antwortet auf unsere Telegramme
};

enum class ArmResult : uint8_t { OK, ZU_FRUEH, BEDIENTEIL_AKTIV };

struct DriverConfig {
  LinkConfig link;
  PlanConfig plan;
  int64_t quietUs = (int64_t)LIVE_QUIET_MS * 1000;        // (Standard 6 s, Build-Flag LIVE_QUIET_MS) so lange muss der Bus ohne fremdes Telegramm beobachtet worden sein, bevor wir senden dürfen
  uint32_t valuesFreshMs = 15000;    // Schaltbyte/Restdauer älter: unbekannt, der Planer wartet
};

class GriffinDriver : public ILinkSink {
 public:
  explicit GriffinDriver(const DriverConfig& c = DriverConfig()) : cfg_(c), link_(c.link), plan_(c.plan) {}

  // --- Bus-Task ---
  void onTelegram(const Telegram& t, int64_t nowUs);     // jedes gelesene Telegramm (auch eigene und im Beobachten)
  void onValues(const PlantValues& v, uint32_t nowMs) { v_ = v; vNowMs_ = nowMs; }
  ArmResult arm(int64_t nowUs, bool resume = false);     // Sitzung starten (Aufrufer prüft TxGate); nur bei ruhigem Bus; resume: Wiederaufnahme nach Verbindungsverlust (ruht bis zum geänderten Soll)
  void disarm();                                         // Sitzung beenden, Planer zurücksetzen (Abschalten schon gesendeter Dinge bleibt Sache der LE)
  bool poll(int64_t nowUs, uint32_t nowMs, LinkTx& out); // true: out jetzt über TxGate senden
  void sendFailed() { link_.sendFailed(); }

  // --- ILinkSink ---
  // Ruhen bis zum ersten Befehl: nur ein tatsächlich geänderter Sollwert beendet es. Der Controller schickt sein Start-AUS beim Neustart und bei Buswiederkehr
  // erneut; das darf eine laufende LE nicht abschalten.
  void setDesired(const PlantCommand& c, uint32_t nowMs) override {
    if (c.mode == PlantMode::AUS && haveWant_ && want_.mode != PlantMode::AUS) link_.dropQueued();   // Aus gewinnt: der Planer zieht Aus nach, sobald das Ist es verlangt
    bool changed = haveWant_ ? c != want_ : c.mode != PlantMode::AUS;
    if (haveWant_ && !changed && c.mode != PlantMode::AUS) {   // gleiche Sollwerte, aber die Restzeit wurde geändert (SET_RESTZEIT): das gehört an die LE
      int el = (int)((uint32_t)(nowMs - wantAtMs_) / 60000u), erwartet = (int)want_.dauerMin - el;
      if (abs((int)c.dauerMin - erwartet) > 1) changed = true;
    }
    if (c.lichtNr != (haveWant_ ? want_.lichtNr : 0)) { lichtOffen_ = true; lichtVersuche_ = 0; }
    want_ = c; wantAtMs_ = nowMs; haveWant_ = true;
    if (changed) idle_ = false;
  }
  bool sending() const override { return link_.active(); }
  bool linkOk() const override { return link_.sessionOk(); }

  const GriffinLink& link() const { return link_; }
  const DriverConfig& config() const { return cfg_; }
  const GriffinPlanner& planner() const { return plan_; }
  bool planFailed() const { return plan_.failed(); }
  bool idle() const { return idle_; }   // scharf, aber noch kein Befehl seit dem Start: die LE bleibt unangetastet

 private:
  LeState leState(uint32_t nowMs) const;
  bool lichtSchritt(uint32_t nowMs, PlanOut& out);   // Einmal-Auftrag Licht, auch bei ruhender Sitzung
  DriverConfig cfg_;
  GriffinLink link_;
  GriffinPlanner plan_;
  PlantValues v_;
  uint32_t vNowMs_ = 0;
  PlantCommand want_;
  uint32_t wantAtMs_ = 0;
  bool haveWant_ = false, idle_ = false;
  bool lichtOffen_ = false;
  int lichtVersuche_ = 0;
  uint32_t lichtMs_ = 0;
  int64_t firstUs_ = -1, lastForeignUs_ = -1;
};

}  // namespace sauna
