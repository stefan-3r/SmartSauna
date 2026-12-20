#pragma once
#include <stddef.h>
#include <stdint.h>
#include "telegram.h"

// Vertrag zwischen Protokoll und Bus-Hardware (docs/de/architektur.md, Abschnitt 3/4).
// Implementierungen: UartBusPort (ESP32), später ReplayPlant/SimPlant auf dem PC.
// Der Empfangsweg ist offen; der Sendeweg (write) ist nur über TxGate erreichbar.
class TxGate;

class IBusPort {
 public:
  virtual ~IBusPort() = default;
  virtual void begin() = 0;                 // Start immer im reinen Empfangsmodus (Sender aus)
  virtual bool poll(Telegram& out) = 0;     // true, wenn ein vollständiges Telegramm bereitsteht
  virtual uint32_t frameErrors() const = 0;
  virtual uint32_t baud() const = 0;
  virtual void setBaud(uint32_t baud) = 0;  // Diagnose
  virtual void setInvert(bool inv) = 0;     // Diagnose (Standard: nicht invertiert, docs/de/protokoll.md)
  // Was der Empfänger während der letzten eigenen Sendung selbst gehört hat (Echo über den zweiten Transceiver); 0 = nichts/nicht unterstützt.
  virtual size_t lastTxEcho(uint8_t* out, size_t n) { (void)out; (void)n; return 0; }
  // Sendetiming: leadUs = Treiber im Ruhepegel vor dem ersten Startbit, postUs = Treiber nach dem letzten Stoppbit;
  // fehlstartUs > 0 = absichtlicher Startbit-Puls direkt nach DE an (nur Test der LE-Grenze, docs/de/protokoll.md; sonst 0).
  virtual void setTxTiming(int leadUs, int postUs, int fehlstartUs) { (void)leadUs; (void)postUs; (void)fehlstartUs; }
 private:
  friend class TxGate;
  // Ein Telegramm (wahre Bytes, z. B. aus tf::build) senden. Nur über TxGate.
  virtual bool write(const uint8_t* data, size_t n) = 0;
};
