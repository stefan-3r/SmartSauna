#pragma once
#include <stddef.h>
#include <stdint.h>
#include "ibus_port.h"

// Build-Freigabe für Senden. Standard 0: Senden ist nicht einmal einkompiliert-freischaltbar (SAFETY.md).
// Nur mit ausdrücklicher Nutzerfreigabe per Build-Flag -DSAUNA_TX_BUILD_ALLOWED=1 änderbar.
#ifndef SAUNA_TX_BUILD_ALLOWED
#define SAUNA_TX_BUILD_ALLOWED 0
#endif

enum class TxResult { GESPERRT_BUILD, GESPERRT_LAUFZEIT, BEDIENTEIL_AKTIV, FEHLER, OK };

// Einziger Weg zum Bus. Beim Start gesperrt; Senden braucht Build-Flag, Laufzeitfreigabe und abgezogenes Bedienteil.
class TxGate {
 public:
  static constexpr bool buildAllowed = SAUNA_TX_BUILD_ALLOWED != 0;

  bool unlock();                                  // false, solange das Build-Flag fehlt
  void lock() { unlocked_ = false; mitBedienteil_ = false; }   // lock nimmt auch die Ausnahme zurück
  bool unlocked() const { return unlocked_; }
  void setBedienteilAbgezogen(bool v) { abgezogen_ = v; }
  bool abgezogen() const { return abgezogen_; }
  // Ausnahme für den Fenstertest: senden trotz angestecktem Bedienteil. Nie dauerhaft, lock setzt zurück.
  void setMitBedienteil(bool v) { mitBedienteil_ = v; }
  bool mitBedienteil() const { return mitBedienteil_; }
  TxResult send(IBusPort& port, const uint8_t* data, size_t n);   // wahre Bytes (docs/de/protokoll.md)

 private:
  bool unlocked_ = false;
  bool abgezogen_ = false;   // Standard: Bedienteil gilt als angeschlossen
  bool mitBedienteil_ = false;
};
