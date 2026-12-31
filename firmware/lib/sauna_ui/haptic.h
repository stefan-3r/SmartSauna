#pragma once
#include <stdint.h>
// Haptisches Feedback (HAS_HAPTIC): Ereignisse der Display-Ansicht, ihre Effekte (DRV2605L, ROM-Bibliothek 1) und die Drosselung. Ohne Hardware.
namespace sauna {
enum class HapticEvent : uint8_t { PRESS, RELEASE, PRESS_BIG, RELEASE_BIG, DIAL };

// Effektnummer der ROM-Bibliothek
inline uint8_t hapticEffect(HapticEvent e) {
  switch (e) {
    case HapticEvent::PRESS:       return 1;
    case HapticEvent::RELEASE:     return 5;
    case HapticEvent::PRESS_BIG:   return 17;
    case HapticEvent::RELEASE_BIG: return 19;
    case HapticEvent::DIAL:        return 24;
  }
  return 0;
}

// Drehrad höchstens alle 70 ms; dazwischen liegende Schritte entfallen (kein Nachholen)
class HapticThrottle {
 public:
  static constexpr uint32_t DIAL_MS = 70;
  bool allow(HapticEvent e, uint32_t now) {
    if (e != HapticEvent::DIAL) return true;
    if (dialDone_ && now - lastDial_ < DIAL_MS) return false;
    dialDone_ = true; lastDial_ = now;
    return true;
  }
 private:
  uint32_t lastDial_ = 0;
  bool dialDone_ = false;
};
}  // namespace sauna
