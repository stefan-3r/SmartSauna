#pragma once
#include <freertos/FreeRTOS.h>
#include "values.h"

// Übergabe der Werte vom Bus-Task an den net-Task: kleine Kopie unter Spinlock (kein Warten, keine geteilten Globals).
class SharedValues {
 public:
  void publish(const PlantValues& v) { portENTER_CRITICAL(&mux_); v_ = v; portEXIT_CRITICAL(&mux_); }
  PlantValues get() { portENTER_CRITICAL(&mux_); PlantValues c = v_; portEXIT_CRITICAL(&mux_); return c; }
 private:
  PlantValues v_;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};
