#pragma once
#include "types.h"
#include "values.h"
#include "griffin_driver.h"

namespace sauna {

// IPlant für die echte Leistungseinheit. Status kommt immer aus den dekodierten Busdaten. command merkt sich den Sollwert und gibt ihn an den
// Schreibweg (ILinkSink) weiter, falls einer eingehängt ist; GriffinPlant selbst sendet nie. Ohne Sink oder bei nicht scharfem Sink (Beobachtungsmodus)
// wird nur gezählt. Senden geschieht allein im Bus-Task über GriffinDriver und TxGate (docs/de/architektur.md, SAFETY.md Sicherheit).
class GriffinPlant : public IPlant {
 public:
  uint32_t staleMs = 10000;          // älter: Wert ungültig, Bus gilt als weg (Abfragen kommen etwa alle 0,5-1,5 s)
  uint32_t switchStaleMs = 30000;
  uint32_t holdMs = 3000;            // nach einer Sollwertänderung gilt die LE mindestens so lange als "setzt um" (Befehlsfolge, Abfragezyklen), auch wenn das Ist schon passt
  uint32_t holdAusMs = 8000;         // dasselbe nach dem Wechsel in AUS: eine gerade gesendete Startfolge kann das Ofenbit noch setzen, der Planer zieht Aus erst danach nach
  uint32_t faultMs = 45000;          // so lange darf "setzt um" dauern, danach Störung (Dauerlicht)

  void update(const PlantValues& v, uint32_t nowMs) { v_ = v; now_ = nowMs; }
  PlantStatus status() override;
  void command(const PlantCommand& c) override;
  void setSink(ILinkSink* s) { sink_ = s; }

  const PlantCommand& lastCommand() const { return last_; }
  uint32_t suppressedCommands() const { return suppressed_; }   // Sollwertänderungen, die nicht gesendet wurden

 private:
  SyncState syncState(const PlantStatus& s);
  bool fresh(const Val& x, uint32_t limit) const { return x.valid() && (uint32_t)(now_ - x.ms) <= limit; }
  PlantValues v_;
  uint32_t now_ = 0;
  PlantCommand last_;
  uint32_t suppressed_ = 0;
  bool haveCmd_ = false, pend_ = false;
  uint32_t holdUntilMs_ = 0, pendSinceMs_ = 0;
  ILinkSink* sink_ = nullptr;
};

}  // namespace sauna
