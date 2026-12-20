#pragma once
#include <stdint.h>

// Hardware-Ports des UI (docs/de/architektur.md, Abschnitt 3). Treiber (ST7796S, GT911, LEDC-Backlight) kommen mit dem Display.
namespace sauna {
class IDisplay {   // LVGL flush_cb
 public:
  virtual ~IDisplay() = default;
  virtual void flush(int x1, int y1, int x2, int y2, const uint16_t* rgb565) = 0;
};
class ITouch {     // LVGL read_cb
 public:
  virtual ~ITouch() = default;
  virtual bool read(int& x, int& y) = 0;   // true: Berührung aktiv
};
class IBacklight {
 public:
  virtual ~IBacklight() = default;
  virtual void set(uint8_t percent) = 0;   // 0 = aus
};
}  // namespace sauna
