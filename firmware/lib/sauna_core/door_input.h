#pragma once
#include <stdint.h>

// Türsensor-Eingang aus ioBroker (MQTT `in/door`, docs/de/mqtt.md). Rein, Zeit kommt als Parameter.
// Ohne Meldung seit DOOR_TIMEOUT_MS oder bei "unknown" gilt die Tür als unbekannt.
namespace sauna {

enum class DoorValue : uint8_t { ZU, OFFEN, UNBEKANNT };

constexpr uint32_t DOOR_TIMEOUT_MS = 180000;   // 3 Lebenszeichen (ioBroker sendet alle 60 s)

class DoorInput {
 public:
  void set(DoorValue v, uint32_t nowMs) { value_ = v; lastMs_ = nowMs; got_ = true; }
  bool known(uint32_t nowMs) const { return got_ && value_ != DoorValue::UNBEKANNT && (uint32_t)(nowMs - lastMs_) <= DOOR_TIMEOUT_MS; }
  bool open() const { return value_ == DoorValue::OFFEN; }   // nur sinnvoll, wenn known
 private:
  DoorValue value_ = DoorValue::UNBEKANNT;
  uint32_t lastMs_ = 0;
  bool got_ = false;
};

// Reed-Türkontakt an einem GPIO (docs/de/mqtt.md, config.h DOOR_SENSOR_PIN): entprellt, stabil erst nach DEBOUNCE_MS gleichem Pegel.
// Rein, Zeit als Parameter. Bis zum ersten stabilen Pegel UNBEKANNT.
class ReedDebounce {
 public:
  static constexpr uint32_t DEBOUNCE_MS = 100;
  DoorValue feed(bool closed, uint32_t nowMs) {
    if (!seen_ || closed != raw_) { raw_ = closed; since_ = nowMs; seen_ = true; }
    if ((uint32_t)(nowMs - since_) >= DEBOUNCE_MS) stable_ = closed ? DoorValue::ZU : DoorValue::OFFEN;
    return stable_;
  }
 private:
  bool raw_ = false, seen_ = false;
  uint32_t since_ = 0;
  DoorValue stable_ = DoorValue::UNBEKANNT;
};

}  // namespace sauna
