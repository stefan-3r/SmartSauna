#include "tx_gate.h"

bool TxGate::unlock() {
  if (!buildAllowed) return false;
  unlocked_ = true;
  return true;
}

TxResult TxGate::send(IBusPort& port, const uint8_t* data, size_t n) {
  if (!buildAllowed) return TxResult::GESPERRT_BUILD;
  if (!unlocked_) return TxResult::GESPERRT_LAUFZEIT;
  if (!abgezogen_ && !mitBedienteil_) return TxResult::BEDIENTEIL_AKTIV;   // zwei Sender auf einem Bus stören sich
  return port.write(data, n) ? TxResult::OK : TxResult::FEHLER;
}
