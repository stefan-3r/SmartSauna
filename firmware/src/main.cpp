// Verdrahtung und Tasks (docs/de/architektur.md, Abschnitt 6). Keine Logik.
#include <Arduino.h>
#include "esp_task_wdt.h"
#include "config.h"
#include "build_info.h"
#include "bus_uart.h"
#include "net.h"
#include "log.h"
#include "shared_values.h"
#include "tx_gate.h"
#include "values.h"
#include "devtools.h"
#include "control_runner.h"
#include "mqtt_adapter.h"
#include "griffin_tx.h"
#include "diag.h"
#if FEATURE_UI
#include "ui_runner.h"
#include "lvgl_ui.h"
#endif

static UartBusPort bus;
static TxGate txGate;          // einziger Weg zum Bus; gesperrt (Senden bleibt deaktiviert)
static ValueDecoder decoder;
static SharedValues shared;
#if FEATURE_UI
static UiRunner uiRunner;        // UI-Logik; ohne Display im DevMode per "ui ..." bedienbar
#endif
static ControlRunner control;   // Controller + Anlage (echter Bus, Senden nur im Schreibmodus; im DevMode wahlweise SimPlant)

// bus: Telegramme lesen, Werte dekodieren; im Schreibmodus (FEATURE_LIVE, griffin_tx.h) auch senden, ausschließlich über TxGate.
static void busTask(void*) {
  Telegram t;
  esp_task_wdt_add(nullptr);   // Task-Watchdog: hängt der Bus-Task, startet der ESP neu und übernimmt das laufende Programm (adopt)
  uint32_t t0 = micros();
  for (;;) {
    esp_task_wdt_reset();
    while (bus.poll(t)) {
      decoder.update(t, millis());
      shared.publish(decoder.values());
      devtoolsOnTelegram(t);
      liveOnTelegram(t, decoder.values());
    }
    devtoolsBusTick();
    liveTick();   // Schreibmodus (nur FEATURE_LIVE, ohne `live an` stumm)
    uint32_t t1 = micros();
    vTaskDelay(pdMS_TO_TICKS(1));
    uint32_t t2 = micros();
    diag::busLoop(t2 - t1, t1 - t0);
    diag::busUart(bus.frameErrors(), bus.breaks(), bus.overflows());
    t0 = t2;
  }
}

// control: 10-Hz-Takt (Zustandsautomat, Supervisor, Snapshot). Unabhängig von Display und WLAN.
static void controlTask(void*) {
  TickType_t last = xTaskGetTickCount();
  esp_task_wdt_add(nullptr);   // Task-Watchdog wie im Bus-Task
  for (;;) {
    esp_task_wdt_reset();
    control.tick();
    vTaskDelayUntil(&last, pdMS_TO_TICKS(100));
  }
}

#if FEATURE_UI
// ui: UI-Logik (auch LVGL, nur hier). Läuft mit niedriger Priorität, blockiert Bus und Control nie.
static void uiTask(void*) {
#if FEATURE_DISPLAY
  lvglUiBegin(uiRunner);   // im ui-Task: LVGL-Aufrufe nur hier
  esp_task_wdt_add(nullptr);   // Task-Watchdog wie bus/control: hängt LVGL, Display oder Touch, startet der ESP neu statt einzufrieren
  uint32_t lastTick = 0;
  for (;;) {
    esp_task_wdt_reset();
    uint32_t now = millis();
    if (now - lastTick >= 50) { lastTick = now; uiRunner.tick(); }
    lvglUiLoop();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
#else
  esp_task_wdt_add(nullptr);
  for (;;) {
    esp_task_wdt_reset();
    uiRunner.tick();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
#endif
}
#endif

// net: WLAN, HTTP, OTA, DevTools.
#if FEATURE_UI && !FEATURE_DEVTOOLS
// USB-Konsole des Produktivbuilds: nur "pin reset" (Code der Kindersicherung vergessen). Mit DevTools übernimmt das devtoolsPoll.
static void serialPoll() {
  static char zeile[16];
  static size_t n = 0;
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n') { zeile[n < sizeof zeile ? n : 0] = 0; if (!strcmp(zeile, "pin reset")) uiRunner.pinReset(); n = 0; }
    else if (c != '\r' && n < sizeof zeile) zeile[n++] = c;   // voller Puffer: Zeile ist zu lang und zählt nicht
  }
}
#endif

static void netTask(void*) {
  for (;;) {
    netLoop();
    mqttLoop();
    devtoolsPoll();
#if FEATURE_UI && !FEATURE_DEVTOOLS
    serialPoll();
#endif
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

void setup() {
  Serial.setTxBufferSize(1024);   // Log schreibt in den Puffer statt auf die Leitung zu warten (115200 Bd: ca. 9 ms je 100 Zeichen); vor begin
  Serial.begin(115200);
  bus.begin();   // Empfangsmodus, DE LOW
#if FEATURE_LIVE
  griffinTx().begin(bus, txGate);
#if FEATURE_LIVE_AUTOSTART
  liveRequest(true);
#endif
#endif
  control.begin(shared);
#if FEATURE_UI
  uiRunner.begin(control);
  UiRunner* uiPtr = &uiRunner;
#else
  UiRunner* uiPtr = nullptr;
#endif
  devtoolsBegin(bus, txGate, control, uiPtr);
  netBegin(shared, control, uiPtr);
  mqttBegin(control);
  Con.printf("# Saunasteuerung: Start im Empfangsmodus (DE LOW), Schreibmodus %s. 'help' fuer Befehle.\n",
             FEATURE_LIVE ? (FEATURE_LIVE_AUTOSTART ? "startet selbst" : "nur per live an") : "nicht im Build");
  {
    static const char* const RG[] = {"unbekannt", "Einschalten", "extern (EN/Reset)", "Software-Neustart", "Panic (Absturz)", "Interrupt-Watchdog", "Task-Watchdog", "anderer Watchdog", "Deep-Sleep", "Brownout (Unterspannung)", "SDIO"};
    int r = (int)esp_reset_reason();
    Con.printf("# Reset-Grund: %s (%d)\n", r >= 0 && r < (int)(sizeof RG / sizeof RG[0]) ? RG[r] : "?", r);
  }
  Con.printf("# Build: %s\n", BUILD_INFO);   // nie als Formatstring (Commit-Betreff kann % enthalten)
  TaskHandle_t h = nullptr;
  xTaskCreatePinnedToCore(busTask, "bus", 4096, nullptr, 5, &h, 1); diag::setTask(diag::BUS, h);
  // control 6 KB: 4 KB ließ nur 1,8 KB frei (printf mit %f, Heizmodell); net 10 KB: 8 KB ließ nur 1,4 KB frei (WebServer, OTA, JSON). (gemessen mit /state diag)
  xTaskCreatePinnedToCore(controlTask, "control", 6144, nullptr, 3, &h, 1); diag::setTask(diag::CONTROL, h);
#if FEATURE_UI
  xTaskCreatePinnedToCore(uiTask, "ui", FEATURE_DISPLAY ? 12288 : 6144, nullptr, 1, &h, 1); diag::setTask(diag::UI, h);
#endif
  xTaskCreatePinnedToCore(netTask, "net", 10240, nullptr, 1, &h, 0); diag::setTask(diag::NET, h);
}

void loop() { vTaskDelete(nullptr); }   // Arduino-loop-Task wird nicht gebraucht
