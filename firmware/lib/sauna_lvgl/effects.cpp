#include "effects.h"
#include <initializer_list>
#include <math.h>
#include "../sauna_ui/theme.h"

namespace sauna {
namespace {
constexpr uint32_t CONFETTI_MS = 6000, GLOW_MS = 2000, BUBBLE_MS = 2500;
inline lv_color_t col(uint32_t c) { return lv_color_hex(c); }
lv_obj_t* flaeche(const lv_area_t& a) {   // Overlay-Fläche; Kinder werden auf sie zugeschnitten
  lv_obj_t* o = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_set_pos(o, a.x1, a.y1); lv_obj_set_size(o, lv_area_get_width(&a), lv_area_get_height(&a));
  return o;
}
lv_obj_t* punkt(lv_obj_t* parent, int w, int h, uint32_t farbe, int radius) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, radius, 0); lv_obj_set_style_bg_color(o, col(farbe), 0); lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  return o;
}
void weg(lv_obj_t*& o) { if (o) { lv_obj_delete(o); o = nullptr; } }
}  // namespace

void UiEffects::init() {
  timer_ = lv_timer_create(onTick, 50, this);
  lv_timer_pause(timer_);
}
void UiEffects::onTick(lv_timer_t* t) { ((UiEffects*)lv_timer_get_user_data(t))->tick(); }

void UiEffects::update() {
  if (!timer_) return;
  for (lv_obj_t* o : {glow_, bub_}) {   // Glühen und Blasen pausieren, solange Konfetti läuft
    if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == (conf_ != nullptr)) continue;
    if (conf_) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  }
  lv_timer_set_period(timer_, conf_ ? 33 : 50);
  if (glow_ || bub_ || conf_) lv_timer_resume(timer_); else lv_timer_pause(timer_);
}

void UiEffects::tick() {
  if (glow_) stepGlow(lv_tick_get());
  if (bub_) stepBubbles(lv_tick_elaps(bubStart_));
  if (conf_) stepConfetti(lv_tick_elaps(confStart_));
  update();
}

// ---- Heiz-Glühen ----
void UiEffects::glow(bool an, const lv_area_t& karte) {
  if (!an) { weg(glow_); update(); return; }
  if (glow_) return;
  glow_ = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(glow_);
  lv_obj_remove_flag(glow_, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_set_pos(glow_, karte.x1, karte.y1); lv_obj_set_size(glow_, lv_area_get_width(&karte), lv_area_get_height(&karte));
  lv_obj_set_style_radius(glow_, 16, 0);
  lv_obj_set_style_shadow_color(glow_, col(theme::ORANGE), 0);
  lv_obj_set_style_border_width(glow_, 2, 0); lv_obj_set_style_border_color(glow_, col(theme::ORANGE), 0);
  glowW_ = glowOpa_ = -1;
  stepGlow(lv_tick_get());
  update();
}
void UiEffects::stepGlow(uint32_t t) {
  const float p = 0.5f - 0.5f * cosf(2 * 3.14159265f * (t % GLOW_MS) / GLOW_MS);
  const int w = 6 + (int)(26 * p), opa = 60 + (int)(140 * p) / 8 * 8;   // gestuft: nur bei Änderung neu zeichnen
  if (w == glowW_ && opa == glowOpa_) return;
  glowW_ = w; glowOpa_ = opa;
  lv_obj_set_style_shadow_width(glow_, w, 0); lv_obj_set_style_shadow_spread(glow_, (int)(3 * p), 0);
  lv_obj_set_style_shadow_opa(glow_, (lv_opa_t)opa, 0);
  lv_obj_set_style_border_opa(glow_, (lv_opa_t)(80 + (int)(175 * p)), 0);
}

// ---- Blasen ----
void UiEffects::bubbles(bool an, const lv_area_t& karte) {
  if (!an) { weg(bub_); for (auto& b : b_) b = nullptr; update(); return; }
  if (bub_) return;
  bub_ = flaeche(karte); bubW_ = lv_area_get_width(&karte); bubH_ = lv_area_get_height(&karte);
  static const int R[NB] = {5, 7, 4, 6, 3, 5, 4};
  for (int i = 0; i < NB; i++) b_[i] = punkt(bub_, 2 * R[i], 2 * R[i], theme::BLAU, LV_RADIUS_CIRCLE);
  bubStart_ = lv_tick_get();
  stepBubbles(0);
  update();
}
void UiEffects::stepBubbles(uint32_t t) {
  static const float X[NB] = {0.20f, 0.45f, 0.70f, 0.90f, 0.30f, 0.80f, 0.55f}, PH[NB] = {0.0f, 0.35f, 0.6f, 0.15f, 0.8f, 0.5f, 0.25f};
  static const int R[NB] = {5, 7, 4, 6, 3, 5, 4};
  for (int i = 0; i < NB; i++) {
    const float p = fmodf((float)(t % BUBBLE_MS) / BUBBLE_MS + PH[i], 1.0f);
    const int x = (int)(X[i] * bubW_) + (int)(6 * sinf(p * 9 + i)) - R[i];
    const int y = bubH_ - 16 - (int)(p * (bubH_ - 40)) - R[i];
    lv_obj_set_pos(b_[i], x, y);
    lv_obj_set_style_bg_opa(b_[i], (lv_opa_t)(150 * sinf(p * 3.14159265f)), 0);
  }
}

// ---- Konfetti ----
void UiEffects::confetti(uint32_t vorMs) {
  if (!konfetti_) return;
  weg(conf_);
  confVor_ = vorMs;
  const lv_area_t a = {0, 0, theme::WIDTH - 1, 479};
  conf_ = flaeche(a);
  lv_obj_add_event_cb(conf_, onDraw, LV_EVENT_DRAW_MAIN, this);
  static const uint32_t F[5] = {theme::ORANGE, theme::BLAU, 0xF2C200, 0x34C759, 0xE0457B};
  for (int i = 0; i < NK; i++) {
    Schnipsel& k = k_[i];
    const bool links = i & 1;
    k.x0 = links ? 20 : theme::WIDTH - 20; k.y0 = 485;
    k.hoehe = (float)lv_rand(260, 450);
    k.weite = (links ? 1.f : -1.f) * k.hoehe * (lv_rand(18, 36) / 100.f);   // enger Kegel schräg nach innen
    k.steigen = lv_rand(45, 65) / 100.f;     // s bis zum Gipfel
    k.sinken = (float)lv_rand(65, 105);      // px/s beim Segeln
    k.drift = (float)lv_rand(0, 70) - 35.f;  // fächert erst beim Segeln auf
    k.schwung = lv_rand(30, 45) / 10.f;      // rad/s der Schwünge
    k.start = lv_rand(0, 100) / 1000.f;
    k.dreh = lv_rand(60, 140) / 10.f; k.phase = lv_rand(0, 628) / 100.f;
    k.farbe = F[i % 5]; k.h = (uint8_t)lv_rand(6, 10); k.opa = 0;
    k.a = {0, 0, -1, -1};
  }
  confStart_ = lv_tick_get();
  stepConfetti(0);
  update();
}
void UiEffects::stepConfetti(uint32_t t) {
  if (t < confVor_) return;
  t -= confVor_;
  if (t >= CONFETTI_MS) { weg(conf_); return; }
  const float rest = (CONFETTI_MS - t) / 600.0f;
  for (int i = 0; i < NK; i++) {
    Schnipsel& k = k_[i];
    const float s = t / 1000.0f - k.start;
    if (s < 0) continue;
    const float fehlt = s < k.steigen ? 1 - s / k.steigen : 0, auf = 1 - fehlt * fehlt;   // Steigen, zum Gipfel hin abgebremst
    const float g = s > k.steigen ? s - k.steigen : 0, weich = 1 - expf(-g / 0.2f);   // Zeit seit dem Gipfel, sanfter Übergang
    const float x = k.x0 + k.weite * auf + k.drift * g + 30 * weich * sinf(k.schwung * g + k.phase);
    const float y = k.y0 - k.hoehe * auf + k.sinken * (g - 0.2f * weich);
    const float d = sinf(k.dreh * s + k.phase);                               // Drehen: Breite schwankt, Rückseite blasser
    const int w = 2 + (int)(9 * fabsf(d));
    const lv_area_t neu = {(int)x - w / 2, (int)y, (int)x - w / 2 + w - 1, (int)y + k.h - 1};
    const lv_area_t alt = k.a;
    k.a = neu;
    k.opa = (uint8_t)((d < 0 ? 170 : 255) * (rest < 1 ? rest : 1));
    lv_area_t u = neu;
    if (alt.x2 >= alt.x1) u = {LV_MIN(alt.x1, neu.x1), LV_MIN(alt.y1, neu.y1), LV_MAX(alt.x2, neu.x2), LV_MAX(alt.y2, neu.y2)};
    lv_obj_invalidate_area(conf_, &u);
  }
}
void UiEffects::onDraw(lv_event_t* e) {
  UiEffects* self = (UiEffects*)lv_event_get_user_data(e);
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  const lv_area_t& c = layer->_clip_area;
  for (const Schnipsel& k : self->k_) {
    if (!k.opa || k.a.x2 < c.x1 || k.a.x1 > c.x2 || k.a.y2 < c.y1 || k.a.y1 > c.y2) continue;
    dsc.bg_color = col(k.farbe); dsc.bg_opa = k.opa;
    lv_draw_rect(layer, &dsc, &k.a);
  }
}
}  // namespace sauna
