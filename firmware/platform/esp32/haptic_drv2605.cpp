#include "haptic_drv2605.h"
#if HAS_HAPTIC && FEATURE_DISPLAY
#include <Arduino.h>
#include <Wire.h>
#include "log.h"

namespace haptic {
namespace {
constexpr uint8_t ADDR = 0x5A;
bool da = false;
sauna::HapticThrottle drossel;

bool wr(uint8_t reg, const uint8_t* v, size_t n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v, n);
  return Wire.endTransmission() == 0;
}
bool wr(uint8_t reg, uint8_t v) { return wr(reg, &v, 1); }
int rd(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)ADDR, 1) != 1) return -1;
  return Wire.read();
}
}  // namespace

void begin() {
  da = false;
  const int feedback = rd(0x1A), control3 = feedback < 0 ? -1 : rd(0x1D);
  // Modus: interner Trigger; ERM (0x1A Bit 7 = 0), Open Loop (0x1D Bit 5), Bibliothek 1
  da = control3 >= 0 && wr(0x01, 0x00) && wr(0x1A, feedback & 0x7F) && wr(0x1D, control3 | 0x20) && wr(0x03, 1);
  Con.printf("# haptik: DRV2605L %s\n", da ? "bereit" : "antwortet nicht (Haptik aus)");
}

void play(sauna::HapticEvent e) {
  if (!da || !drossel.allow(e, millis())) return;
  const uint8_t seq[2] = {sauna::hapticEffect(e), 0};   // Sequencer ab 0x04: Effekt, Ende
  // laufenden Effekt abbrechen, damit z. B. Loslassen kurz nach Drücken nicht verloren geht
  if (!(wr(0x0C, 0) && wr(0x04, seq, sizeof seq) && wr(0x0C, 1))) {
    da = false;
    Con.printf("# haptik: DRV2605L antwortet nicht mehr, Haptik aus\n");
  }
}
}  // namespace haptic
#endif
