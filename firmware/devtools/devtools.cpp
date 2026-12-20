#include "devtools.h"
#include "tx_replay.h"
#include "adc_probe.h"
#if FEATURE_DEVTOOLS
#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "esp_timer.h"
#include "build_info.h"
#include "ibus_port.h"
#include "tx_gate.h"
#include "values.h"
#include "console.h"
#include "devtools_cmd.h"

static IBusPort* bus = nullptr;
static TxGate* gate = nullptr;
static ControlRunner* control = nullptr;
static UiRunner* uiRunner = nullptr;
static QueueHandle_t tq = nullptr;
static volatile uint32_t dropped = 0;

static Telegram logbuf[LOG_CAPACITY];
static uint32_t logCount = 0;
static char label[40] = "start";

static void printHalf(const Half& h) {
  for (int i = 0; i < h.len; i++) Con.printf("%s%02X%s", i ? " " : "", h.data[i], h.err[i] ? "*" : "");
}

// Eine JSON-Zeile je Telegramm (maschinenlesbar). Wahre Bytes: A = Bedienteil (54 51 …), B = Leistungseinheit (54 52 …), own = eigene Sendung.
static void printTelegram(const Telegram& t) {
  Con.lock();   // Zeile besteht aus mehreren Aufrufen
  Con.printf("{\"id\":%lu,\"t_us\":%lld,\"label\":\"%s\",\"code\":%d,\"crc_a\":%d,\"crc_b\":%d,\"own\":%d,\"junk\":%d,\"A\":\"",
             (unsigned long)t.id, (long long)t.t_us, label, t.code, t.crc_a, t.crc_b, t.own ? 1 : 0, t.junk);
  printHalf(t.a);
  Con.printf("\",\"B\":\"");
  printHalf(t.b);
  Con.printf("\"}\n");
  Con.unlock();
}

void devtoolsBegin(IBusPort& b, TxGate& g, ControlRunner& c, UiRunner* u) {
  bus = &b; gate = &g; control = &c; uiRunner = u;
  txReplayBegin(b, g);
  adcProbeBegin();
  tq = xQueueCreate(16, sizeof(Telegram));   // Puffer für Last im net-Task (WLAN/HTTP)
  Con.lock(); Con.unlock();                  // Mutex vor den Tasks anlegen
}

void devtoolsOnTelegram(const Telegram& t) {
  txReplayOnTelegram(t);
  adcProbeOnTelegram(t);
  if (!tq || xQueueSend(tq, &t, 0) != pdTRUE) dropped = dropped + 1;
}

// Zugriff für devtools_cmd.cpp
const Telegram& devtoolsLogAt(uint32_t i) { return logbuf[i % LOG_CAPACITY]; }
uint32_t devtoolsLogCount() { return logCount; }
uint32_t devtoolsDropped() { return dropped; }
void devtoolsPrintTelegram(const Telegram& t) { printTelegram(t); }
char* devtoolsLabel() { return label; }
size_t devtoolsLabelSize() { return sizeof label; }
IBusPort& devtoolsBus() { return *bus; }
ControlRunner& devtoolsControl() { return *control; }
UiRunner* devtoolsUi() { return uiRunner; }   // nullptr ohne FEATURE_UI

void devtoolsBusTick() { txReplayTick(); }

void devtoolsPoll() {
  Telegram t;
  while (tq && xQueueReceive(tq, &t, 0) == pdTRUE) {
    logbuf[logCount % LOG_CAPACITY] = t; logCount++;
    printTelegram(t);
    char cmd[112];
    if (describeCommand(t, cmd, sizeof cmd)) Con.printf("# Befehl: %s\n", cmd);   // Bedienteil -> Leistungseinheit, Klartext, filterbar in der Web-UI
    else if (describeResponse(t, cmd, sizeof cmd)) {   // Leistungseinheit -> Bedienteil; Klartext nur bei Änderung je Abfragecode (die Rohbytes stehen in jeder JSON-Zeile, das halbiert das Log-Volumen)
      static char last[3][112];
      int k = t.b.code() == code::Q_STATUS ? 0 : t.b.code() == code::Q_IST ? 1 : t.b.code() == code::Q_NACHLAUF ? 2 : -1;
      if (k < 0 || strcmp(last[k], cmd) != 0) { if (k >= 0) snprintf(last[k], sizeof last[k], "%s", cmd); Con.printf("# Antwort: %s\n", cmd); }
    }
  }
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { devtoolsHandleCmd(line); line = ""; } else line += c;
  }
}
#endif
