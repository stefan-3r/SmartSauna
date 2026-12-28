#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "control_runner.h"
#include "ui_controller.h"

enum class UiTarget : uint8_t { PANEL, WEB };

// ui-Task: führt die UI-Logik aus. Zwei unabhängige Instanzen mit eigener Navigation: Display (ohne Display im DevMode per "ui ..." bedienbar)
// und Web-UI (Quelle WEB, ohne Schlafmodus). Beide sprechen mit dem Controller nur über Cmd/SET_CONFIG; Blockieren Bus und Control nie.
class UiRunner : public sauna::ICmdSink, public sauna::IPinStore {
 public:
  UiRunner() : disp_(*this, sauna::Config(), sauna::Source::TOUCH), web_(*this, sauna::Config(), sauna::Source::WEB) {}
  void begin(ControlRunner& control);
  void tick();                                                         // ui-Task (20 Hz)
  bool post(const sauna::UiEvent& e, UiTarget t = UiTarget::PANEL);  // jeder Task, nicht blockierend
  // Taste per Namen ("gear", "plus", "item", ...), n = Wiederholungen bzw. Index bei "item". "show" nur für das Display (DevMode).
  bool postKey(const char* key, int n, UiTarget t, bool allowShow);
  void getWebModel(sauna::UiModel& m);                                 // Kopie für /ui
  void getPanelModel(sauna::UiModel& m);                               // Kopie für die LVGL-View (Display)
  bool panelTastenGesperrt() const { return panelGesperrt_; }         // UiController::tastenGesperrt des Displays, für den Touch-Treiber

  void submit(const sauna::Cmd& c) override;
  void savePin(uint16_t code, uint8_t fehler) override;
  void pinReset() { pinReset_ = true; }   // jeder Task; Code vergessen (HTTP mit Anmeldung oder USB)
  void applyConfig(const sauna::Config& c) override;
  void restartDevice() override { restartAt_ = millis() + 600; if (!restartAt_) restartAt_ = 1; }   // verzögert, damit die HTTP-Antwort noch rausgeht

 private:
  struct Item { sauna::UiEvent e; UiTarget t; };
  ControlRunner* control_ = nullptr;
  QueueHandle_t q_ = nullptr;
  sauna::UiController disp_, web_;
  sauna::PinLock pin_;                                                // Kindersicherung, gemeinsam für Display und Web
  volatile bool pinReset_ = false;
  uint8_t lastBl_ = 255;
  volatile uint32_t restartAt_ = 0;                                    // != 0: ESP.restart zu diesem Zeitpunkt
  sauna::UiSettings saved_;                                            // zuletzt gespeicherte Anzeige-Einstellungen (NVS "uiset")
  void syncSettings();                                                 // Web und Display teilen die Einstellungen, Änderungen gehen in NVS
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  sauna::UiModel webModel_, panelModel_;
  volatile bool panelGesperrt_ = false;
};
