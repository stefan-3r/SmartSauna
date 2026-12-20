#pragma once
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "driver/uart.h"
#include "ibus_port.h"
#include "run_assembler.h"
#include "config.h"

// ESP32-UART-Adapter hinter IBusPort, wahre Rahmung (docs/de/protokoll.md): UART 8N1, nicht invertiert. Empfang über UART1 (RO an PIN_BUS_RX):
// alle Bytes zwischen zwei Pausen (> GAP_TELEGRAM_US) bilden einen Lauf, parseRun zerlegt ihn in Bedienteil- und LE-Rahmen.
// Der Sender des Transceivers (DE) startet LOW und bleibt es, außer in Envs mit SAUNA_TX_BUILD_ALLOWED=1 (Schreibmodus, Test-Envs): dann sendet write, nur über TxGate.
class UartBusPort : public IBusPort {
 public:
  void begin() override;
  bool poll(Telegram& out) override;
  uint32_t frameErrors() const override { return frameErrors_; }
  uint32_t breaks() const { return breaks_; }
  uint32_t overflows() const { return overflows_; }   // UART-FIFO/Puffer übergelaufen (Daten verworfen)
  uint32_t baud() const override { return baud_; }
  void setBaud(uint32_t baud) override;
  void setInvert(bool inv) override;
  size_t lastTxEcho(uint8_t* out, size_t n) override { size_t k = echoLen_ < n ? echoLen_ : n; memcpy(out, echo_, k); return k; }
  void setTxTiming(int leadUs, int postUs, int fehlstartUs) override {
    lead_ = leadUs < 0 ? 0 : leadUs > 2000 ? 2000 : leadUs;
    tpost_ = postUs < 0 ? 0 : postUs > 1000 ? 1000 : postUs;
    fehl_ = fehlstartUs < 0 ? 0 : fehlstartUs > 200 ? 200 : fehlstartUs;
  }

 private:
  bool write(const uint8_t* data, size_t n) override;   // ohne SAUNA_TX_BUILD_ALLOWED: false, DE bleibt LOW

  static constexpr uart_port_t PORT = UART_NUM_1;
  QueueHandle_t evq_ = nullptr;
  uint32_t baud_ = 0;
  bool inv_ = false;
  int lead_ = 150, tpost_ = 150, fehl_ = 0;   // Griffin hält 78-181 µs Ruhepegel vor dem Startbit und 60-410 µs danach
  uint8_t echo_[48];
  size_t echoLen_ = 0;   // Echo der letzten eigenen Sendung (vor dem Flush gelesen)
  uint32_t frameErrors_ = 0, breaks_ = 0, overflows_ = 0;
  RunAssembler asm_{GAP_TELEGRAM_US};   // Bytelauf -> Telegramm (rein, lib/sauna_proto/run_assembler.h, gegen Mitschnitte getestet)
};
