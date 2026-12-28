#pragma once
#include "lvgl.h"

// Bildschirm-Effekte der Sauna-UI auf lv_layer_top (über der View, nicht antippbar): Heiz-Glühen, Blasen, Konfetti.
// Ein Timer (50 ms, bei Konfetti 33 ms) läuft nur, solange ein Effekt aktiv ist. Keine Drehung, keine Gesamt-Deckkraft (beides braucht Zwischenebenen, vgl. ui_view.cpp abblenden).
// Aufruf nur aus dem ui-Task.
namespace sauna {
class UiEffects {
 public:
  void init();
  void ohneKonfetti() { konfetti_ = false; }                         // Simulator: Schnipsel verdecken sonst die folgenden Ansichten
  void glow(bool an, const lv_area_t& karte);                          // pulsierender Schein um die Karte (2 s Periode)
  void bubbles(bool an, const lv_area_t& karte);                       // Blasen steigen in der Karte auf
  void confetti(uint32_t vorMs = 0);                                   // einmal: zwei Kanonen schießen von unten, Schnipsel segeln herab (ca. 6 s)
 private:
  static constexpr int NB = 7, NK = 48;   // NK < LV_INV_BUF_SIZE, sonst zeichnet LVGL den ganzen Schirm neu
  struct Schnipsel { float x0, y0, weite, hoehe, steigen, sinken, drift, schwung, start, dreh, phase; uint32_t farbe; uint8_t h, opa; lv_area_t a; };
  static void onDraw(lv_event_t* e);
  static void onTick(lv_timer_t* t);
  void tick();
  void stepGlow(uint32_t t);
  void stepBubbles(uint32_t t);
  void stepConfetti(uint32_t t);
  void update();   // Timer an/aus je nach aktiven Effekten
  bool konfetti_ = true;
  lv_timer_t* timer_ = nullptr;
  lv_obj_t* glow_ = nullptr; int glowW_ = -1, glowOpa_ = -1;
  lv_obj_t *bub_ = nullptr, *b_[NB] = {}; uint32_t bubStart_ = 0; int bubW_ = 0, bubH_ = 0;
  lv_obj_t* conf_ = nullptr; Schnipsel k_[NK] = {}; uint32_t confStart_ = 0, confVor_ = 0;
};
}  // namespace sauna
