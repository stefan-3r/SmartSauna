#include "bus_uart.h"
#include <Arduino.h>
#include "esp_timer.h"
#include "config.h"
#include "tx_gate.h"
#include "hal/uart_ll.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"

// Leitungsinvertierung des UART. inv_ ist die Diagnose (RX und TX zusammen, Bus selbst ist nicht invertiert, protocol.md 30);
// BUS_HW_RX_INVERT (74HC4049 auf der Platine) invertiert zusätzlich nur RX (XOR mit inv_), TX bleibt unberührt.
// txInv: TXD-Invertierung für den Fehlstart-Test (write); RX-Anteil bleibt auch beim Senden erhalten (Echo/Antwort).
static int lineMask(bool diag, bool txInv) {
  int m = 0;
  if (diag != (BUS_HW_RX_INVERT != 0)) m |= UART_SIGNAL_RXD_INV;
  if (diag || txInv) m |= UART_SIGNAL_TXD_INV;
  return m;
}

void UartBusPort::setInvert(bool i) {
  inv_ = i;
  uart_set_line_inverse(PORT, lineMask(inv_, false));
}

void UartBusPort::begin() {
  baud_ = BUS_BAUD_DEFAULT;
  inv_ = BUS_RX_INVERT;
#if BUS_USE_TRANSCEIVER
  pinMode(PIN_BUS_DE, OUTPUT);
  digitalWrite(PIN_BUS_DE, LOW);   // Empfangsmodus: Sender aus (Sicherheitsregel)
#endif
  uart_config_t c = {};
  c.baud_rate = baud_; c.data_bits = UART_DATA_8_BITS; c.parity = UART_PARITY_DISABLE;
  c.stop_bits = UART_STOP_BITS_1; c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  c.source_clk = UART_SCLK_DEFAULT;
  uart_driver_install(PORT, 1024, 0, 256, &evq_, 0);   // tiefe Ereigniswarteschlange: der Bus-Task kann durch Last >10 ms verzögert sein
  uart_param_config(PORT, &c);
#if SAUNA_TX_BUILD_ALLOWED
  uart_set_pin(PORT, PIN_BUS_TX, PIN_BUS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);   // DE bleibt LOW bis TxGate freigibt
#else
  uart_set_pin(PORT, UART_PIN_NO_CHANGE, PIN_BUS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
#endif
  setInvert(inv_);
  uart_set_rx_timeout(PORT, 2);    // Lesen nach 2 Symbolzeiten Ruhe, für genaue Zeitstempel
  uart_set_rx_full_threshold(PORT, 1);
}

// Senden in wahrer Rahmung (docs/de/protokoll.md): Ruhe = DI HIGH = A>B, der UART sendet nicht invertiert; so liegt beim Einschalten des Treibers sofort
// der Ruhepegel an und es entsteht kein Startbit-Puls (die LE verwirft Telegramme mit Puls >= 35-40 µs, protocol.md 32).
// fehl_ > 0 erzeugt diesen Puls absichtlich (nur Test): TX bleibt dafür kurz invertiert (Ruhe LOW) und wird nach fehl_ µs umgeschaltet.
// Danach steht das Gesendete als Seite a im Empfang (own), damit die Antwort der LE (ab ca. 1,1 ms nach dem Stoppbit) im selben Telegramm landet.
bool UartBusPort::write(const uint8_t* d, size_t n) {
#if SAUNA_TX_BUILD_ALLOWED && BUS_USE_TRANSCEIVER
  if (!d || n == 0 || n > MAX_HALF) return false;
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  uart_dev_t* hw = UART_LL_GET_HW(PORT);
  uart_set_baudrate(PORT, BUS_TX_BAUD);                       // Bedienteil: 127,2 µs/Bit
  uart_ll_inverse_signal(hw, lineMask(false, fehl_ > 0));
  delayMicroseconds(30);                                      // Pegelwechsel am RX abklingen lassen, dann Eingang leeren
  uart_flush_input(PORT);
  portENTER_CRITICAL(&mux);                                   // Puls genau: keine Unterbrechung zwischen DE an und Umschalten
  gpio_set_level((gpio_num_t)PIN_BUS_DE, 1);                  // Sender an (DE und /RE)
  if (fehl_ > 0) { esp_rom_delay_us(fehl_); uart_ll_inverse_signal(hw, lineMask(false, false)); }
  portEXIT_CRITICAL(&mux);
  delayMicroseconds(lead_);                                   // Ruhepegel (A>B) vor dem ersten Startbit
  uart_write_bytes(PORT, (const char*)d, n);
  int64_t t0 = esp_timer_get_time();
  while (!uart_ll_is_tx_idle(hw) && esp_timer_get_time() - t0 < 100000) { }   // aktiv warten, kein RTOS-Tick
  bool ok = uart_ll_is_tx_idle(hw);
  delayMicroseconds(tpost_);                                  // Ruhepegel nach dem letzten Stoppbit, dann loslassen (LE schaltet ab ca. 1,1 ms ein)
  gpio_set_level((gpio_num_t)PIN_BUS_DE, 0);                  // zurück auf Empfang
  int e = uart_read_bytes(PORT, echo_, sizeof echo_, 0);      // eigene Sendung, wie sie der Empfänger hörte (Diagnose)
  echoLen_ = e > 0 ? (size_t)e : 0;
  uart_set_baudrate(PORT, baud_);
  setInvert(inv_);
  uart_flush_input(PORT); xQueueReset(evq_);
  asm_.seedOwn(d, n, t0, esp_timer_get_time());               // Gesendetes als Seite a, die Antwort folgt im selben Lauf
  return ok;
#else
  (void)d; (void)n;
  return false;
#endif
}

void UartBusPort::setBaud(uint32_t b) { baud_ = b; uart_set_baudrate(PORT, b); }

bool UartBusPort::poll(Telegram& out) {
  uart_event_t ev;
  while (xQueueReceive(evq_, &ev, 0) == pdTRUE) {
    int64_t now = esp_timer_get_time();
    if (ev.type == UART_BREAK) {   // Leitung lange auf Startbit-Pegel (z. B. Treiber eines Senders schaltet ab); 0x00-Rahmen verwerfen
      uint8_t junk; uart_read_bytes(PORT, &junk, 1, 0);
      breaks_++;
    } else if (ev.type == UART_FRAME_ERR || ev.type == UART_PARITY_ERR) {
      frameErrors_++;  // Byte wird trotzdem gelesen (DATA-Zweig); ein falsches Byte fällt über die CRC auf
    } else if (ev.type == UART_DATA) {
      uint8_t buf[64];
      size_t rest = ev.size;   // ganz lesen: übrig gebliebene Bytes würden sonst einem späteren Ereignis (BREAK) zugeordnet
      while (rest > 0) {
        int n = uart_read_bytes(PORT, buf, min(rest, sizeof buf), 0);
        if (n <= 0) break;
        rest -= (size_t)n;
        asm_.feed(buf, (size_t)n, now);
      }
    } else if (ev.type == UART_FIFO_OVF || ev.type == UART_BUFFER_FULL) {
      overflows_++;
      uart_flush_input(PORT); xQueueReset(evq_);
      asm_.discard();                             // angefangener Lauf ist unvollständig
      break;                                      // Warteschlange ist geleert
    }
  }
  // erst alle Ereignisse abholen (Bus-Task kann verzögert sein), dann Telegrammende: Pause > GAP_TELEGRAM_US nach dem letzten Byte (Bedienteil -> Antwort der LE: ca. 2,5-3 ms, nächstes Telegramm: 498 ms)
  return asm_.poll(esp_timer_get_time(), out);
}
