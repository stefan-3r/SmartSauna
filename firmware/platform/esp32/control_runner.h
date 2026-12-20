#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "controller.h"
#include "door_input.h"
#include "griffin_plant.h"
#include "nvs_storage.h"
#include "guarded_storage.h"
#include "shared_values.h"
#include "config.h"
#if FEATURE_DEVTOOLS
#include "sim_plant.h"
#endif

// Nachricht an den control-Task (POD, Queue). Befehle kommen von jedem Frontend; die Sim-/Plant-Nachrichten gibt es nur im DevMode.
struct ControlMsg {
  enum Kind : uint8_t { CMD, SET_CONFIG, PLANT_BUS, PLANT_SIM, SIM_DOOR, DOOR_INPUT, SIM_WATER, SIM_BUS, SIM_SPEED, SIM_RESET, SET_GANG, ETA_INFO, ETA_RESET } kind = CMD;
  sauna::Cmd cmd;
  sauna::Config cfg;               // nur SET_CONFIG
  int a = 0;
};

// Ergebnis eines Befehls aus MQTT (für <prefix>/result)
struct ControlResultMsg { sauna::CmdType type; sauna::CmdResult result; sauna::Source source; };

struct ControlInfo {
  bool sim = false;              // false: echte Leistungseinheit (gesendet wird nur im Schreibmodus, griffin_tx.h)
  uint8_t speed = 1;             // Zeitraffer, nur in Sim
  uint32_t suppressed = 0;       // Sollwerte, die ohne aktiven Schreibmodus nicht gesendet wurden
};

// Besitzt Controller, Anlage und Sensoren; läuft im control-Task (10 Hz). Andere Tasks sprechen nur über post und snapshot.
// Ohne Display lauffähig: das Display ist nur ein weiteres Frontend (FEATURE_DISPLAY, später).
class ControlRunner {
 public:
  ControlRunner();
  void begin(SharedValues& values);
  void tick();                                   // control-Task
  bool post(const ControlMsg& m);                // jeder Task, nicht blockierend
  void get(sauna::SaunaSnapshot& s, ControlInfo& i);
  bool popResult(ControlResultMsg& r);
  bool popUiResult(ControlResultMsg& r);         // Befehle mit Quelle TOUCH oder WEB (UI-Instanzen)
  sauna::Config getConfig();           // nur Befehle mit Quelle MQTT; ein Verbraucher (MQTT-Adapter)

 private:
  struct PlantSwitch : sauna::IPlant {
    sauna::IPlant* target = nullptr;
    sauna::PlantStatus status() override { return target->status(); }
    void command(const sauna::PlantCommand& c) override { target->command(c); }
  };
  struct RunnerSensors : sauna::ISensors {   // Sim (DevMode) überschreibt den MQTT-Eingang
    bool present = DOOR_SENSOR_MQTT != 0 || DOOR_SENSOR_PIN >= 0, open = false, known = true;
    bool simDoor = false;                    // true: present/open/known kommen aus `sim door`
    sauna::DoorInput input;
    sauna::ReedDebounce reed;                // nur mit DOOR_SENSOR_PIN >= 0
    bool doorPresent() override { return present; }
    bool doorOpen() override { return simDoor ? open : input.open(); }
    bool doorKnown() override { return simDoor ? known : input.known(millis()); }   // echte Zeit: die Frische gilt unabhängig vom Zeitraffer
  };
  void handle(const ControlMsg& m);
  void logState(bool force);

  SharedValues* values_ = nullptr;
  QueueHandle_t q_ = nullptr;
  QueueHandle_t rq_ = nullptr;
  QueueHandle_t uiq_ = nullptr;
  sauna::Config pubCfg_;
  NvsStorage storage_;
  sauna::GuardedStorage guard_{storage_};   // Controller speichert über den Dekorator: in der Simulation wird sein Zustand nicht gespeichert (Einstellungen schon)
  sauna::GriffinPlant griffin_;
  PlantSwitch plant_;
  RunnerSensors sensors_;
  sauna::SaunaController ctl_;
#if FEATURE_DEVTOOLS
  sauna::SimPlant sim_;
#endif
  bool simActive_ = false;
  uint8_t speed_ = 1;
  uint32_t lastReal_ = 0, vnow_ = 0;
  sauna::State lastState_ = sauna::State::AUS;
  uint8_t lastErr_ = 0xFF;
  const char* lastTuer_ = "";
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  sauna::SaunaSnapshot pub_;
  ControlInfo info_;

};
