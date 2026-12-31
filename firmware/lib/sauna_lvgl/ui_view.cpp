#include "ui_view.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <initializer_list>
#include "icons.h"
#include "fonts.h"
#include "lang_gen.h"
#include "../sauna_ui/theme.h"

namespace sauna {
namespace {
inline lv_color_t col(uint32_t c) { return lv_color_hex(c); }
const uint32_t HELLGRAU = 0xC4C4C4;   // "nicht ok": hellgrau auf Weiß, Symbol durchgestrichen
const uint32_t LEISTE = 0xF2F2F2;     // Statusleiste ohne Störung: ganz hellgrau, hebt sich vom weißen Grund ab
const uint32_t STALE = 0xB5B5B5;      // veraltete Werte
const uint32_t WARN_TEXT = 0x7A5C00;  // Info-Seite, Warnzeile
const int W = theme::WIDTH, INNEN = theme::WIDTH - 32;

lv_obj_t* box(lv_obj_t* parent, int w, int h) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, w, h);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}
lv_obj_t* flex(lv_obj_t* parent, int w, int h, lv_flex_flow_t flow, lv_flex_align_t main, lv_flex_align_t cross, int gap = 0) {
  lv_obj_t* o = box(parent, w, h);
  lv_obj_set_flex_flow(o, flow);
  lv_obj_set_flex_align(o, main, cross, cross);
  lv_obj_set_style_pad_gap(o, gap, 0);
  return o;
}
// Senkrecht scrollbare Liste; der Balken erscheint nur, wenn der Inhalt nicht passt, rechts neben den Zeilen
void scrollbar(lv_obj_t* l) {
  lv_obj_set_width(l, theme::WIDTH - 32 + 10); lv_obj_set_style_pad_right(l, 10, 0);
  lv_obj_add_flag(l, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scroll_dir(l, LV_DIR_VER); lv_obj_set_scrollbar_mode(l, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_width(l, 4, LV_PART_SCROLLBAR); lv_obj_set_style_radius(l, 2, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(l, LV_OPA_COVER, LV_PART_SCROLLBAR); lv_obj_set_style_bg_color(l, lv_color_hex(0x9A9A9A), LV_PART_SCROLLBAR);
}
lv_obj_t* spacer(lv_obj_t* parent) { lv_obj_t* s = box(parent, 1, 1); lv_obj_set_flex_grow(s, 1); return s; }
lv_obj_t* icon(lv_obj_t* parent, const char* name, int px, uint32_t color) {
  lv_obj_t* img = lv_image_create(parent);
  const lv_image_dsc_t* d = icons::find(name, px);
  if (d) lv_image_set_src(img, d);
  lv_obj_set_style_image_recolor(img, col(color), 0);
  lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
  return img;
}
lv_obj_t* label(lv_obj_t* parent, const char* txt, const lv_font_t* f, uint32_t color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, col(color), 0);
  return l;
}
void schalter(lv_obj_t* parent, bool an) {   // Schiebeschalter wie unter iOS: grün mit Knopf rechts bzw. grau mit Knopf links
  lv_obj_t* sw = box(parent, 51, 31);
  lv_obj_remove_flag(sw, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_radius(sw, 16, 0); lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(sw, col(an ? 0x34C759 : 0xE9E9EA), 0);
  lv_obj_t* k = box(sw, 27, 27);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(k, an ? 22 : 2, 2);
  lv_obj_set_style_radius(k, 14, 0); lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(k, col(0xFFFFFF), 0);
  lv_obj_set_style_shadow_width(k, 6, 0); lv_obj_set_style_shadow_opa(k, LV_OPA_30, 0); lv_obj_set_style_shadow_offset_y(k, 2, 0); lv_obj_set_style_shadow_color(k, col(0x000000), 0);
}
void rahmen(lv_obj_t* o, uint32_t color, int radius) {
  lv_obj_set_style_border_width(o, 2, 0); lv_obj_set_style_border_color(o, col(color), 0); lv_obj_set_style_radius(o, radius, 0);
}
lv_obj_t* track(lv_obj_t* parent, int pct, uint32_t color, bool dünn, int w = INNEN, bool rechts = false) {   // Balken: Restanteil bzw. Fortschritt 0..100
  lv_obj_t* b = lv_bar_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w, dünn ? 6 : 10);
  if (rechts) lv_bar_set_range(b, 100, 0); else lv_bar_set_range(b, 0, 100);   // umgekehrter Bereich: von rechts gefüllt, wird links kürzer
  lv_bar_set_value(b, pct, LV_ANIM_OFF);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(b, col(0xE5E5EA), 0); lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR); lv_obj_set_style_bg_color(b, col(color), LV_PART_INDICATOR); lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  if (color != theme::FG) {   // Verlauf: helle Tönung der Bedeutungsfarbe nach voller Farbe (bei rechtsbündigem Balken einfarbig)
    lv_obj_set_style_bg_color(b, rechts ? col(color) : lv_color_mix(col(color), col(0xFFFFFF), 110), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(b, col(color), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(b, rechts ? LV_GRAD_DIR_NONE : LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
  }
  return b;
}
const lv_font_t* numFont(int px) {
  switch (px) { case 28: return &sauna_num_28; case 36: return &sauna_num_36; case 48: return &sauna_num_48; case 68: return &sauna_num_68; case 64: return &sauna_num_64;
    case 76: return &sauna_num_76; case 92: return &sauna_num_92; default: return &sauna_num_100; }
}
// Schriftzug auf dem Klebeband: aus den Glyphen der Schrift zusammengesetzt und um 45° gedreht (einmalig), damit er der Sprache folgt
const int BAND_PX = 64, BAND_W = 80, BAND_H = 24;
uint32_t utf8(const char*& s) {
  uint32_t c = (uint8_t)*s++;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  if (n) c &= 0x3F >> n;
  while (n-- && *s) c = (c << 6) | ((uint8_t)*s++ & 0x3F);
  return c;
}
const lv_image_dsc_t* bandText() {
  static uint8_t out[BAND_PX * BAND_PX];
  static lv_image_dsc_t dsc;
  if (dsc.data) return &dsc;
  const lv_font_t* f = &sauna_text_16;
  uint8_t* flat = (uint8_t*)lv_malloc(BAND_W * BAND_H);
  lv_draw_buf_t* glyph = lv_draw_buf_create(32, 32, LV_COLOR_FORMAT_A8, 0);
  if (flat && glyph) {
    memset(flat, 0, BAND_W * BAND_H);
    lv_point_t sz;
    lv_text_get_size(&sz, TR_BUTTON_NEXT, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int x = (BAND_W - sz.x) / 2;
    const int base = (BAND_H - f->line_height) / 2 + f->line_height - f->base_line;
    for (const char* s = TR_BUTTON_NEXT; *s;) {
      lv_font_glyph_dsc_t g;
      if (!lv_font_get_glyph_dsc(f, &g, utf8(s), 0)) continue;
      const lv_draw_buf_t* b = g.box_w && g.box_h ? (const lv_draw_buf_t*)lv_font_get_glyph_bitmap(&g, glyph) : nullptr;
      const uint32_t stride = lv_draw_buf_width_to_stride(g.box_w, LV_COLOR_FORMAT_A8);
      if (b) for (int gy = 0; gy < g.box_h; gy++) for (int gx = 0; gx < g.box_w; gx++) {
        const int px = x + g.ofs_x + gx, py = base - g.ofs_y - g.box_h + gy;
        if (px >= 0 && px < BAND_W && py >= 0 && py < BAND_H) flat[py * BAND_W + px] = b->data[gy * stride + gx];
      }
      x += g.adv_w;
    }
    const float k = 0.70710678f;
    for (int y = 0; y < BAND_PX; y++) for (int x2 = 0; x2 < BAND_PX; x2++) {
      const float dx = x2 + 0.5f - BAND_PX / 2, dy = y + 0.5f - BAND_PX / 2;
      const float u = (dx + dy) * k + BAND_W / 2 - 0.5f, w = (dy - dx) * k + BAND_H / 2 - 0.5f;
      const int u0 = (int)floorf(u), w0 = (int)floorf(w);
      const float a = u - u0, c = w - w0;
      auto at = [&](int i, int j) -> float { return i >= 0 && i < BAND_W && j >= 0 && j < BAND_H ? flat[j * BAND_W + i] : 0; };
      out[y * BAND_PX + x2] = (uint8_t)((at(u0, w0) * (1 - a) + at(u0 + 1, w0) * a) * (1 - c) + (at(u0, w0 + 1) * (1 - a) + at(u0 + 1, w0 + 1) * a) * c + 0.5f);
    }
  }
  if (glyph) lv_draw_buf_destroy(glyph);
  lv_free(flat);
  dsc.header.magic = LV_IMAGE_HEADER_MAGIC; dsc.header.cf = LV_COLOR_FORMAT_A8;
  dsc.header.w = BAND_PX; dsc.header.h = BAND_PX; dsc.header.stride = BAND_PX;
  dsc.data_size = sizeof out; dsc.data = out;
  return &dsc;
}
intptr_t code(UiEventType t, int index = 0) { return ((int)t << 8) | (index & 0xFF); }
// Schrift der großen Zahl in den Karten: dreistellige Zahlen kleiner (ein Wechsel ändert das Layout und baut neu auf)
const lv_font_t* kartenFont(const char* num) { return (strlen(num) > 2 && !strchr(num, ':')) ? numFont(48) : numFont(68); }
void vonText(const ViewModel& v, char* b, size_t n) {   // Unterzeile der Restzeitkarte
  if (v.etaAnzeige) { if (v.bereitUm[0]) snprintf(b, n, TR_MAIN_READY_AT, v.bereitUm); else snprintf(b, n, TR_MAIN_UNTIL_READY); }   // Prognose des Heizmodells statt Restlaufzeit
  else snprintf(b, n, TR_MAIN_OF_HOURS, v.gesamt);
}
void wartetText(const ViewModel& v, char* b, size_t n) { snprintf(b, n, TR_VENT_STARTS_IN, (unsigned)((v.restSek + 59) / 60)); }
void setzeText(lv_obj_t* l, const char* t) { if (l && strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t); }   // nur bei Änderung (LVGL legt den Text neu an)
void setzeBalken(lv_obj_t* b, int pct) { if (b && lv_bar_get_value(b) != pct) lv_bar_set_value(b, pct, LV_ANIM_OFF); }
void setzeIcon(lv_obj_t* img, const char* name, int px) { const lv_image_dsc_t* d = icons::find(name, px); if (img && d && lv_image_get_src(img) != d) lv_image_set_src(img, d); }
// Modell ohne die Felder, die die Startseite an Ort und Stelle nachführt oder gar nicht anzeigt (backlight, fertigIn, etaMin, fertigGrob)
void ohneLaufende(const UiModel& x, UiModel& y) {
  y = x;
  ViewModel& v = y.home;
  memset(v.istTemp, 0, sizeof v.istTemp); memset(v.istFeuchte, 0, sizeof v.istFeuchte); memset(v.restzeit, 0, sizeof v.restzeit);
  memset(v.bereitUm, 0, sizeof v.bereitUm); memset(v.fertigIn, 0, sizeof v.fertigIn);
  v.etaMin = 0; v.fertigGrob = false; v.restSek = 0; v.balkenTemp = v.balkenFeuchte = v.balkenZeit = 0; v.heiztOfen = v.heiztVerdampfer = false;
  y.backlight = 0;
}
}  // namespace

bool UiView::nurLaufendeWerte(const UiModel& m) const {
  if (!have_ || m.screen != UiScreen::HOME || prev_.screen != UiScreen::HOME) return false;
  const ViewModel &a = prev_.home, &b = m.home;
  if (kartenFont(a.istTemp) != kartenFont(b.istTemp) || kartenFont(a.istFeuchte) != kartenFont(b.istFeuchte) || kartenFont(a.restzeit) != kartenFont(b.restzeit)) return false;
  static UiModel x, y;   // statisch: zwei Modelle wären für den Stack des ui-Tasks unnötig groß; nur der ui-Task ruft das auf
  ohneLaufende(prev_, x); ohneLaufende(m, y);
  return !memcmp(&x, &y, sizeof x);
}

void UiView::nachfuehren(const UiModel& m) {
  const ViewModel& v = m.home;
  char t[40];
  setzeText(dyn_[IST_T], v.istTemp); setzeText(dyn_[IST_H], v.istFeuchte); setzeText(dyn_[REST], v.restzeit);
  if (dyn_[VON]) { vonText(v, t, sizeof t); setzeText(dyn_[VON], t); }
  if (dyn_[WARTET]) { wartetText(v, t, sizeof t); setzeText(dyn_[WARTET], t); }
  setzeBalken(dyn_[BAR_T], v.balkenTemp); setzeBalken(dyn_[BAR_H], v.balkenFeuchte); setzeBalken(dyn_[BAR_Z], v.balkenZeit);
  setzeIcon(dyn_[ICON_T], v.heiztOfen ? "thermo-voll" : "thermo", 36); setzeIcon(dyn_[ICON_H], v.heiztVerdampfer ? "blasen-voll" : "blasen", 36);
  prev_ = m;
  inPlace_++;
}

void UiView::build(lv_obj_t* screen, EventCb cb, void* user) {
  cb_ = cb; user_ = user;
  lv_obj_set_style_bg_color(screen, col(theme::BG), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
  root_ = screen;
  lv_obj_set_user_data(root_, this);
  fx_.init();
  lv_timer_create(onBlink, 500, this);   // 1 Hz Blinken; ändert nur die Deckkraft des 12-px-Lichts, kein Neuaufbau
}

void UiView::setBlink(bool hell) {
  blinkHell_ = hell;
  if (syncDot_) lv_obj_set_style_bg_opa(syncDot_, hell ? LV_OPA_COVER : LV_OPA_30, 0);
}
void UiView::onBlink(lv_timer_t* t) { UiView* v = (UiView*)lv_timer_get_user_data(t); if (v->syncDot_) v->setBlink(!v->blinkHell_); }

// Karten der Wertezeile (wie in home(): Position 16/48, Höhe HT, Breite KW bzw. voll ohne Verdampfer)
static lv_area_t karteTemp() {
#if HAS_STEAMER
  return {16, 48, 16 + (INNEN - 12) / 2 - 1, 48 + 200 - 1};
#else
  return {16, 48, 16 + INNEN - 1, 48 + 184 - 1};
#endif
}
#if HAS_STEAMER
static lv_area_t karteFeuchte() { const int kw = (INNEN - 12) / 2; return {16 + kw + 12, 48, 16 + INNEN - 1, 48 + 200 - 1}; }
#endif

void UiView::wirken(const UiModel& m) {
  const ViewModel& v = m.home;
  const bool lauf = m.screen == UiScreen::HOME && !m.sleeping && (v.screen == State::AUFHEIZEN || v.screen == State::BETRIEBSBEREIT);
  if (have_ && lauf && fxState_ == State::AUFHEIZEN && v.screen == State::BETRIEBSBEREIT) fx_.confetti();   // Übergang Aufheizen -> Bereit
  fxState_ = (m.screen == UiScreen::HOME && !m.sleeping) ? v.screen : State::AUS;
  fx_.glow(lauf && v.heiztOfen, karteTemp());
#if HAS_STEAMER
  fx_.bubbles(lauf && v.heiztVerdampfer, karteFeuchte());
#endif
}

void UiView::emit(UiEventType t, int index) { if (cb_) { UiEvent e; e.type = t; e.index = index; cb_(e, user_); } }

uint32_t UiView::clicks_ = 0;

int UiView::clickCode(lv_obj_t* o) {
  for (; o; o = lv_obj_get_parent(o)) {
    uint32_t n = lv_obj_get_event_count(o);
    for (uint32_t i = 0; i < n; i++) {
      lv_event_dsc_t* d = lv_obj_get_event_dsc(o, i);
      if (lv_event_dsc_get_cb(d) == UiView::onClick) return (int)(intptr_t)lv_event_dsc_get_user_data(d);
    }
  }
  return -1;
}

void UiView::onClick(lv_event_t* e) {
  clicks_++;
  intptr_t v = (intptr_t)lv_event_get_user_data(e);
  UiView* self = (UiView*)lv_obj_get_user_data(lv_screen_active());
  if (self) self->emit((UiEventType)(v >> 8), (int)(v & 0xFF));
}
void UiView::onPress(lv_event_t* e) { onClick(e); }   // PRESSED und Wiederholung beim Halten (Plus/Minus)

#if HAS_HAPTIC
void UiView::onHaptic(lv_event_t* e) {
  UiView* self = (UiView*)lv_obj_get_user_data(lv_screen_active());
  if (!self) return;
  const bool gross = lv_event_get_user_data(e) != nullptr, drueckt = lv_event_get_code(e) == LV_EVENT_PRESSED;
  self->vibriere(drueckt ? (gross ? HapticEvent::PRESS_BIG : HapticEvent::PRESS) : (gross ? HapticEvent::RELEASE_BIG : HapticEvent::RELEASE));
}
#endif

// Rückmeldung beim Drücken: Flächen leicht abdunkeln, durchsichtige Zeilen grau hinterlegen; Aktionen an die Anlage mit dickerem Rahmen.
// Kein Verkleinern: transform_scale braucht in LVGL eine Zwischenebene (RAM). Der Wartezustand ergibt sich von selbst: die Ansicht wird beim nächsten Modell neu aufgebaut.
static void druckStil(lv_obj_t* o, bool aktion, bool gross = false) {
#if HAS_HAPTIC   // vibriert genau dort, wo sich beim Drücken die Farbe ändert
  for (lv_event_code_t c : {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
    lv_obj_add_event_cb(o, UiView::onHaptic, c, (void*)(intptr_t)gross);
#else
  (void)gross;
#endif
  if (lv_obj_get_style_bg_opa(o, LV_PART_MAIN) == LV_OPA_TRANSP) {
    lv_obj_set_style_bg_color(o, lv_color_hex(0xEBEBEB), LV_STATE_PRESSED); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_STATE_PRESSED);
  } else {
    lv_obj_set_style_color_filter_dsc(o, &lv_color_filter_shade, LV_STATE_PRESSED); lv_obj_set_style_color_filter_opa(o, LV_OPA_20, LV_STATE_PRESSED);
  }
  if (aktion) lv_obj_set_style_border_width(o, 4, LV_STATE_PRESSED);
}
// Gesperrt/deaktiviert: 40 % Deckkraft für Text, Symbole, Hintergrund und Rahmen, rekursiv. Nicht lv_obj_set_style_opa: das zeichnet über eine
// Zwischenebene (bis LV_DRAW_LAYER_SIMPLE_BUF_SIZE am Stück vom Heap); schlug die Anforderung fehl, fehlten Symbole, LVGL hing oder stürzte ab.
static void abblenden(lv_obj_t* o) {
  lv_obj_set_style_text_opa(o, LV_OPA_40, 0);
  lv_obj_set_style_image_opa(o, LV_OPA_40, 0);
  lv_obj_set_style_border_opa(o, LV_OPA_40, 0);
  lv_obj_set_style_outline_opa(o, (lv_opa_t)(lv_obj_get_style_outline_opa(o, LV_PART_MAIN) * 40 / 100), 0);
  lv_opa_t bg = lv_obj_get_style_bg_opa(o, LV_PART_MAIN);
  if (bg > LV_OPA_TRANSP) lv_obj_set_style_bg_opa(o, (lv_opa_t)(bg * 40 / 100), 0);
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) abblenden(lv_obj_get_child(o, (int32_t)i));
}

static void klick(lv_obj_t* o, UiEventType t, int index = 0) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  druckStil(o, t == UiEventType::HOME_HEISS || t == UiEventType::HOME_FEUCHT || t == UiEventType::HOME_AUS || t == UiEventType::HOME_LUEFTEN ||
               t == UiEventType::HOME_SKIP || t == UiEventType::HOME_ABBRECHEN || t == UiEventType::START,
            t == UiEventType::HOME_HEISS || t == UiEventType::HOME_FEUCHT);
  lv_obj_add_event_cb(o, UiView::onClick, LV_EVENT_CLICKED, (void*)code(t, index));
}

void UiView::update(const UiModel& m) {
  // Aufschub-Merker zurücksetzen, sobald kein Finger aufliegt: auch wenn das Modell gleich bleibt und unten früh zurückgekehrt wird
  // (sonst blieb der Zeitpunkt eines früheren Drucks stehen, beim nächsten Druck galt die 2-s-Frist als abgelaufen und der Klick ging verloren,)
  lv_indev_t* in = lv_indev_get_next(nullptr);
  const bool gedrueckt = in && lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED;
  if (!gedrueckt) aufschubSeit_ = 0;
  wirken(m);
  if (have_ && !memcmp(&prev_, &m, sizeof m)) return;
  if (have_ && uhr_ && m.sleeping && m.uhr) { uhrNachfuehren(m); return; }
  // Wert-Dialog: nur Zahl und Ring nachführen, damit gehaltene Plus/Minus-Tasten nicht verschwinden
  if (have_ && arc_ && m.screen == UiScreen::WERT_DIALOG && prev_.screen == UiScreen::WERT_DIALOG && !strcmp(prev_.dlgLabel, m.dlgLabel) &&
      prev_.dlgColor == m.dlgColor && !memcmp(&prev_.status, &m.status, sizeof m.status) && !strcmp(prev_.message, m.message) && prev_.sleeping == m.sleeping) {
    lv_arc_set_value(arc_, m.dlgFill);
#if HAS_HAPTIC   // nur eigene Drehrad-Schritte, die den Wert ändern (nicht Web/MQTT, nicht am Anschlag); Modell folgt dem Schritt verzögert
    if (drehSchritt_ && lv_tick_elaps(drehSchritt_) < 200 && strcmp(prev_.dlgValue, m.dlgValue)) vibriere(HapticEvent::DIAL);
#endif
    prev_ = m;
    setDlgValue(m.dlgValue);
    setDlgInfo(m);
    return;
  }
  // Uhrzeit-Dialog: nur die beiden Zahlen nachführen (gehaltene Pfeiltasten bleiben bestehen)
  if (have_ && zeitH_ && m.screen == UiScreen::ZEIT_DIALOG && prev_.screen == UiScreen::ZEIT_DIALOG && !memcmp(&prev_.status, &m.status, sizeof m.status) &&
      !strcmp(prev_.message, m.message) && prev_.sleeping == m.sleeping) {
    prev_ = m;
    char hh[4] = {m.dlgValue[0], m.dlgValue[1], 0}, mm[4] = {m.dlgValue[3], m.dlgValue[4], 0};
    lv_label_set_text(zeitH_, hh); lv_label_set_text(zeitM_, mm);
    return;
  }
  if (have_ && pinPunkte_ && m.screen == UiScreen::PIN && prev_.screen == UiScreen::PIN && !strcmp(prev_.title, m.title) &&
      (prev_.pinSperreSek != 0) == (m.pinSperreSek != 0) && prev_.sleeping == m.sleeping) { pinNachfuehren(m); return; }
  // Startseite, nur laufende Werte geändert: an Ort und Stelle nachführen (kein Löschen und Neuanlegen, auch während eines Drucks sicher)
  if (nurLaufendeWerte(m)) { nachfuehren(m); return; }
  // Nicht neu aufbauen, solange ein Finger liegt: das Löschen der gedrückten Taste beendet den Druck, CLICKED käme nie
  //.
  // Höchstens 2 s aufschieben, damit ein klemmender Touch die Anzeige nicht einfriert.
  const uint32_t jetzt = lv_tick_get();
  if (have_ && gedrueckt) {
    if (!aufschubSeit_) aufschubSeit_ = jetzt | 1;
    if (jetzt - aufschubSeit_ < 2000) return;
  }
  const int32_t scrollY = liste_ && prev_.screen == m.screen && !strcmp(prev_.title, m.title) ? lv_obj_get_scroll_y(liste_) : 0;
  liste_ = nullptr;
  prev_ = m; have_ = true;
  rebuilds_++;
  lv_obj_clean(root_);
  arc_ = dlgValue_ = dlgUnit_ = dlgHint_ = zeitH_ = zeitM_ = syncDot_ = uhr_ = pinPunkte_ = pinSub_ = pinZeit_ = nullptr;
  memset(dyn_, 0, sizeof dyn_);
  lv_obj_set_style_bg_color(root_, col(m.sleeping && m.uhr ? 0x000000 : theme::BG), 0);
  if (m.sleeping) { if (m.uhr) uhr(); return; }   // ohne Uhr: Backlight aus, Inhalt leer
  if (m.screen == UiScreen::PIN) { pinSeite(m); return; }   // Vollbild ohne Leiste
  bar(m);
  switch (m.screen) {
    case UiScreen::HOME: home(m); break;
    case UiScreen::WERT_DIALOG: dialog(m); break;
    case UiScreen::ZEIT_DIALOG: zeitDialog(m); break;
    case UiScreen::INFO: info(m); break;
    default: liste(m); break;
  }
  if (liste_ && scrollY > 0) { lv_obj_update_layout(liste_); lv_obj_scroll_to_y(liste_, scrollY, LV_ANIM_OFF); }
  toast(m);
}

// Ruheanzeige: Analoguhr. Ein einziges Objekt, das alles selbst zeichnet; so wird beim Sekundenschritt nur die Fläche der Zeiger neu gesendet.
namespace {
constexpr int UHR_X = 160, UHR_Y = 240;
lv_point_precise_t uhrPunkt(float grad, int r) {
  const float a = grad * 3.14159265f / 180.0f;
  return {(lv_value_precise_t)lroundf(UHR_X + sinf(a) * r), (lv_value_precise_t)lroundf(UHR_Y - cosf(a) * r)};
}
void uhrStrich(lv_layer_t* layer, float grad, int r0, int r1, int breite, uint32_t farbe, bool rund) {
  lv_draw_line_dsc_t d; lv_draw_line_dsc_init(&d);
  d.p1 = uhrPunkt(grad, r0); d.p2 = uhrPunkt(grad, r1);
  d.width = breite; d.color = col(farbe); d.round_start = d.round_end = rund;
  lv_draw_line(layer, &d);
}
void uhrKreis(lv_layer_t* layer, int d, uint32_t farbe, int rand) {
  lv_draw_rect_dsc_t r; lv_draw_rect_dsc_init(&r);
  r.radius = LV_RADIUS_CIRCLE; r.bg_color = col(rand ? 0x000000 : farbe);
  r.border_color = col(farbe); r.border_width = rand;
  const lv_area_t a = {UHR_X - d / 2, UHR_Y - d / 2, UHR_X + d / 2, UHR_Y + d / 2};
  lv_draw_rect(layer, &r, &a);
}
float gradStd(const UiModel& m) { return (m.uhrStd % 12) * 30.0f + m.uhrMin * 0.5f; }
// Fläche eines Zeigers vom Gegenende bis zur Spitze neu zeichnen
void uhrSchmutzig(lv_obj_t* o, float grad, int hinten, int spitze) {
  const lv_point_precise_t a = uhrPunkt(grad + 180, hinten), b = uhrPunkt(grad, spitze);
  constexpr int RAND = 12;   // Strichbreite und Mittenring
  const lv_area_t f = {(int32_t)LV_MIN(a.x, b.x) - RAND, (int32_t)LV_MIN(a.y, b.y) - RAND, (int32_t)LV_MAX(a.x, b.x) + RAND, (int32_t)LV_MAX(a.y, b.y) + RAND};
  lv_obj_invalidate_area(o, &f);
}
}  // namespace

void UiView::zeichneUhr(lv_event_t* e) {
  const UiModel& m = ((UiView*)lv_event_get_user_data(e))->prev_;
  lv_layer_t* l = lv_event_get_layer(e);
  for (int i = 0; i < 60; i++) uhrStrich(l, i * 6, i % 5 ? 137 : 124, 146, i % 5 ? 2 : 4, i % 5 ? 0x808080 : 0xFFFFFF, false);
  const float std_ = gradStd(m), min_ = m.uhrMin * 6.0f, sek = m.uhrSek * 6.0f;
  uhrStrich(l, std_, 0, 26, 3, 0xFFFFFF, false); uhrStrich(l, std_, 24, 74, 11, 0xFFFFFF, true);
  uhrStrich(l, min_, 0, 26, 3, 0xFFFFFF, false); uhrStrich(l, min_, 24, 112, 7, 0xFFFFFF, true);
  uhrKreis(l, 16, 0xFFFFFF, 3);
  uhrStrich(l, sek + 180, 0, 26, 2, theme::ROT, true); uhrStrich(l, sek, 0, 120, 2, theme::ROT, true);
  uhrKreis(l, 6, theme::ROT, 0);
}

void UiView::uhr() {
  uhr_ = lv_obj_create(root_);
  lv_obj_remove_style_all(uhr_);
  lv_obj_set_size(uhr_, W, 480);
  lv_obj_add_event_cb(uhr_, zeichneUhr, LV_EVENT_DRAW_MAIN, this);
}

void UiView::uhrNachfuehren(const UiModel& m) {
  uhrSchmutzig(uhr_, prev_.uhrSek * 6.0f, 28, 122); uhrSchmutzig(uhr_, m.uhrSek * 6.0f, 28, 122);
  if (m.uhrMin != prev_.uhrMin || m.uhrStd != prev_.uhrStd) {
    uhrSchmutzig(uhr_, gradStd(prev_), 0, 80); uhrSchmutzig(uhr_, gradStd(m), 0, 80);
    uhrSchmutzig(uhr_, prev_.uhrMin * 6.0f, 0, 116); uhrSchmutzig(uhr_, m.uhrMin * 6.0f, 0, 116);
  }
  prev_ = m;
  inPlace_++;
}

// Leiste (docs/de/ui.md): nur Symbole; auf der Startseite ist jedes antippbar und öffnet die Info-Zeile.
void UiView::bar(const UiModel& m) {
  const bool red = m.status.bus, start = m.screen == UiScreen::HOME;
  bool wachsend = false;   // eine Beschriftung füllt den Platz links und kürzt bei Bedarf; sonst Abstandshalter
  lv_obj_t* b = flex(root_, W, 40, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, col(red ? theme::ROT : LEISTE), 0);
  lv_obj_set_style_pad_hor(b, 4, 0);
  constexpr int SLOT_B = 34;   // Breite der Leistensymbole (Symbol 28 px; vorher 40): schafft Platz für Titel und Synchronisationslicht
  const uint32_t fg = red ? 0xFFFFFF : theme::FG, nok = red ? 0xFFB3B3 : HELLGRAU;
  auto slot = [&](const char* ic, uint32_t color, bool chip, UiEventType ev, int row, bool tippbar) {
    lv_obj_t* s = flex(b, SLOT_B, 40, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (chip) { lv_obj_set_style_bg_color(s, col(theme::GELB), 0); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0); lv_obj_set_style_radius(s, 10, 0); lv_obj_set_size(s, 38, 34); }
    icon(s, ic, 28, color);
    if (tippbar) {
      klick(s, ev, row);
      if (!chip) {   // Leiste ist schon hellgrau bzw. rot: deutlich dunklere Druckfläche
        lv_obj_set_style_bg_color(s, col(red ? 0x9E0000 : 0xC4C4C4), LV_STATE_PRESSED); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_STATE_PRESSED); lv_obj_set_style_radius(s, 8, LV_STATE_PRESSED);
      }
    }
    return s;
  };
  if (m.screen != UiScreen::HOME) {   // Unterseiten: Zurück und Titel; Leistensymbole nur Anzeige
    lv_obj_t* z = slot("zurueck", fg, false, UiEventType::BACK, 0, true);
    (void)z;
    if (red) icon(b, "achtung", 28, fg);
    else {
      const char* t = m.screen == UiScreen::WERT_DIALOG ? m.dlgLabel : m.title;
      lv_obj_t* l = label(b, t, &sauna_text_24, theme::FG);
      lv_obj_set_flex_grow(l, 1); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); wachsend = true;
    }
  } else if (red) slot("achtung", fg, false, UiEventType::STATUS, 0, true);
  else {   // Betriebsart wie modeLabel der Web-UI
    const ViewModel& v = m.home;
    const bool tropfen = v.modus == Symbol::TROPFEN;
#if HAS_STEAMER
    const char* name = tropfen ? TR_PROGRAM_STEAM : TR_PROGRAM_DRY;
#endif
    lv_obj_set_style_pad_left(b, 12, 0);
    lv_obj_set_style_pad_gap(b, 3, 0);
    if (v.screen == State::AUFHEIZEN || v.screen == State::BETRIEBSBEREIT) {
      icon(b, tropfen ? "tropfen" : "flamme", 28, tropfen ? theme::BLAU : theme::ORANGE);
      char t[40];
#if HAS_STEAMER
      snprintf(t, sizeof t, "%s · %s", name, v.screen == State::AUFHEIZEN ? TR_STATUS_HEATING : TR_STATUS_READY);
#else
      snprintf(t, sizeof t, "%s", v.screen == State::AUFHEIZEN ? TR_STATUS_HEATING : TR_STATUS_READY);
#endif
      lv_obj_t* l = label(b, t, &sauna_text_16, theme::FG);
      lv_obj_set_flex_grow(l, 1); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); wachsend = true;
    } else if (v.screen == State::LUEFTEN_NACHHEIZEN) {
      icon(b, "luefter", 28, theme::FG);
      lv_obj_t* l = label(b, TR_STATUS_DRYING, &sauna_text_16, theme::FG);
      lv_obj_set_flex_grow(l, 1); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); wachsend = true;
    } else if (v.zeitstart[0]) {   // Zeitstart scharf: gelber Chip mit Wecker, Zielzeit und Programmsymbol
      lv_obj_t* c = flex(b, LV_SIZE_CONTENT, 34, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 6);
      lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(c, col(theme::GELB_BLASS), 0); lv_obj_set_style_radius(c, 12, 0);
      lv_obj_set_style_pad_left(c, 6, 0); lv_obj_set_style_pad_right(c, 8, 0);
      icon(c, "wecker", 28, theme::FG);
      label(c, v.zeitstart, &sauna_text_19, theme::FG);
      if (!(m.status.wasser && m.status.tuer))   // beide Warnungen: ohne Programmsymbol, sonst fällt das Zahnrad aus der Leiste
        icon(c, v.zeitProg == 2 ? "tropfen" : "flamme", 28, v.zeitProg == 2 ? theme::BLAU : theme::ORANGE);
      klick(c, UiEventType::STATUS, 6);   // Tipp öffnet die Zeitsteuerung
      lv_obj_set_style_bg_color(c, col(0xE8CF70), LV_STATE_PRESSED);
      if (m.kindersicherung) {   // Platz sparen: das Schloss schaut halb hinter dem Chip hervor
        lv_obj_t* s = box(b, 17, 28);
        lv_obj_set_style_margin_left(s, -3, 0);
        lv_obj_set_pos(icon(s, "schloss", 28, theme::FG), -11, 0);
        klick(s, UiEventType::STATUS, 8);
        lv_obj_set_ext_click_area(s, 10);   // nur halb sichtbar, Tippfläche größer
      }
    } else { lv_obj_t* l = label(b, TR_STATE_OFF, &sauna_text_19, theme::GRAU); lv_obj_set_flex_grow(l, 1); wachsend = true; }
  }
  if (!wachsend) spacer(b);
  const StatusBar& st = m.status;
  if (st.sync) {   // Abgleichslicht links von den Symbolen: 1 = Leistungseinheit setzt den Befehl noch um (blinkt), 2 = setzt ihn nicht um (Dauerlicht rot)
    lv_obj_t* l = box(b, 12, 12);
    lv_obj_set_style_radius(l, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(l, col(st.sync == 2 ? 0xD32F2F : 0xF5A000), 0);
    if (red) lv_obj_set_style_border_width(l, 2, 0), lv_obj_set_style_border_color(l, col(0xFFFFFF), 0);   // auf roter Leiste weiß umrandet
    if (st.sync == 1) { syncDot_ = l; setBlink(blinkHell_); }
  }
  if (m.kindersicherung && !(start && !red && m.home.screen == State::AUS && m.home.zeitstart[0])) slot("schloss", fg, false, UiEventType::STATUS, 8, start);
  const bool voll = (m.kindersicherung || st.sync) && (m.home.screen != State::AUS || m.home.zeitstart[0]);
  const bool eng = HAS_LIGHT && start && (st.wasser || st.tuer || voll);   // dann ist kein Platz für WLAN/MQTT "alles gut"
  if (st.wasser) slot("wasser-leer", theme::FG, true, UiEventType::STATUS, 1, start);
  if (st.tuer) slot("tuer-offen", theme::FG, true, UiEventType::STATUS, 2, start);
  if (st.mqttAktiv && !(eng && st.mqtt)) slot(st.mqtt ? "mqtt" : "mqtt-x", st.mqtt ? fg : nok, false, UiEventType::STATUS, 5, start);
  if (!(eng && st.wlan)) slot(st.wlan ? "wlan" : "wlan-x", st.wlan ? fg : nok, false, UiEventType::STATUS, 3, start);
  if (HAS_LIGHT && start) slot(st.licht ? "lampe-an" : "lampe", st.licht && !red ? 0xC77700 : fg, false, UiEventType::LICHT, 0, true);
  if (start || (m.screen != UiScreen::MENU && m.screen != UiScreen::WERT_DIALOG && m.screen != UiScreen::ZEIT_DIALOG)) slot("zahnrad", fg, false, UiEventType::GEAR, 0, true);   // Menü von jeder Seite, nicht im Wert-Dialog
}

// ---- Startseite ----
void UiView::home(const UiModel& m) {
  const ViewModel& v = m.home;
  const uint32_t zahl = v.veraltet ? STALE : theme::FG;
  lv_obj_t* c = flex(root_, INNEN, 416, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, 12);
  lv_obj_set_pos(c, 16, 48);

  auto taste = [&](int h, const char* ic, int px, uint32_t color, const char* titel, const lv_font_t* tf, const char* info, bool gesperrt, UiEventType ev, bool empf = false) {
    lv_obj_t* t = flex(c, INNEN, h, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 2);
    rahmen(t, theme::FG, 18);
    icon(t, ic, px, color);
    label(t, titel, tf, theme::FG);
    if (info && info[0]) label(t, info, &sauna_text_19, theme::GRAU);
    if (gesperrt) abblenden(t); else klick(t, ev);
    return t;
  };
  lv_obj_t* p = c;   // Elternobjekt der folgenden Blöcke (laufende Zustände: Wertebereich, der den freien Platz gleichmäßig verteilt)
  // Karten (docs/de/ui.md): Zahl links, rechts daneben Symbol über Einheit, darunter Ziel und Balken. Immer dieselbe Größe;
  // nur eine dreistellige Zahl wird kleiner. Antippen der Karte öffnet die Einstellung. aktiv=false: nur grauer Wert an derselben Stelle.
  const int KW = (INNEN - 12) / 2;
  // slot 0 Temperatur, 1 Feuchte, 2 Restzeit: die laufenden Teile werden in dyn_ gemerkt (nachfuehren)
  auto karte = [&](lv_obj_t* parent, int w, int h, int slot, const char* num, const char* einheit, const char* ic, uint32_t farbe, const char* ziel, int pct, bool aktiv, int sollIdx, bool mitte, bool rechts = false, const lv_font_t* nfo = nullptr) {
    static const Dyn ZAHL[3] = {IST_T, IST_H, REST}, BALKEN[3] = {BAR_T, BAR_H, BAR_Z};
    const lv_font_t* nf = nfo ? nfo : kartenFont(num);
    const uint32_t zc = aktiv ? zahl : 0x9A9A9A;
    lv_obj_t* k = flex(parent, w, h, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_top(k, 8, 0); lv_obj_set_style_pad_bottom(k, 12, 0); lv_obj_set_style_pad_left(k, 10, 0); lv_obj_set_style_pad_right(k, 8, 0);
    if (aktiv) { rahmen(k, 0xCFCFCF, 16); klick(k, UiEventType::SOLL, sollIdx); }
    const int gw = w - 18;   // Innenbreite
    lv_obj_t* kopf = mitte ? flex(k, gw, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START) : k;
    lv_obj_t* blk = mitte ? flex(kopf, LV_SIZE_CONTENT, LV_SIZE_CONTENT, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, 6) : k;
    lv_obj_t* zr = flex(blk, LV_SIZE_CONTENT, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, 2);
    dyn_[ZAHL[slot]] = label(zr, num, nf, zc);
    // Symbol oben, Einheit unten auf der Grundlinie der Zahl: Spalte so hoch wie die Zahl, Abstand unten = Grundlinie Zahl - Grundlinie Einheit
    lv_obj_t* sd = flex(zr, 38, lv_font_get_line_height(nf), LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(sd, 2, 0);
    int pb = nf->base_line - sauna_text_19.base_line; lv_obj_set_style_pad_bottom(sd, pb > 0 ? pb : 0, 0);
    if (aktiv) { lv_obj_t* i = icon(sd, ic, 36, farbe); if (slot == 0) dyn_[ICON_T] = i; else if (slot == 1) dyn_[ICON_H] = i; }
    else box(sd, 1, 36);
    label(sd, einheit, &sauna_text_19, zc);
    if (!aktiv) return k;
    if (ziel[0]) { lv_obj_t* z = label(blk, ziel, &sauna_text_19, theme::GRAU); if (slot == 2) dyn_[VON] = z; }
    else spacer(blk);
    dyn_[BALKEN[slot]] = track(k, pct, farbe, false, gw, rechts);
    return k;
  };
  auto wertezeile = [&]() {
#if HAS_STEAMER
    const int HT = 200, HZ = 144;
#else
    const int HT = 184, HZ = 160;   // ohne Verdampfer: zwei Karten ähnlicher Höhe
#endif
    lv_obj_t* r = flex(c, INNEN, HT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, 12);
    char zt[24], zf[24];
    snprintf(zt, sizeof zt, TR_MAIN_TARGET_TEMP, v.sollTemp); snprintf(zf, sizeof zf, TR_MAIN_TARGET_HUMIDITY, v.sollFeuchte);
#if !HAS_STEAMER
    karte(r, INNEN, HT, 0, v.istTemp, "°C", v.heiztOfen ? "thermo-voll" : "thermo", theme::ORANGE, v.ziele ? zt : "", v.balkenTemp, true, 0, true, false, strlen(v.istTemp) > 2 ? numFont(76) : numFont(100));   // volle Breite, ohne Feuchte: große Zahl
#else
    karte(r, KW, HT, 0, v.istTemp, "°C", v.heiztOfen ? "thermo-voll" : "thermo", theme::ORANGE, v.ziele ? zt : "", v.balkenTemp, true, 0, false);
    karte(r, KW, HT, 1, v.istFeuchte, "%", v.heiztVerdampfer ? "blasen-voll" : "blasen", theme::BLAU, v.wasserLeer ? TR_INFO_WATER_EMPTY : v.ziele ? zf : "", v.balkenFeuchte, v.zeigeFeuchte, 1, false);
#endif
    char von[40];
    vonText(v, von, sizeof von);
    karte(c, INNEN, HZ, 2, v.restzeit, "h", "timer", theme::FG, von, v.balkenZeit, true, 2, true, v.etaAnzeige);
  };
  auto unten = [&](const char* ic, const char* txt, int w, UiEventType ev) {   // Aus / Abbrechen: ganz unten rechts
    lv_obj_t* r = flex(c, INNEN, 48, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* k = flex(r, w, 48, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 6);
    rahmen(k, theme::GRAU_RAHMEN, 14);
    if (ic) icon(k, ic, 28, theme::FG);
    label(k, txt, &sauna_text_19, theme::FG);
    klick(k, ev);
  };
  auto werteBereich = [&]() {   // füllt den Platz über der unteren Taste und verteilt die Blöcke gleichmäßig
    lv_obj_t* w = flex(c, INNEN, 1, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(w, 1);
    p = w;
  };

  switch (v.screen) {
    case State::AUS:
#if !HAS_STEAMER
      taste(202 * 2 + 12, "flamme", 104, theme::ORANGE, TR_BUTTON_START_BIG, &sauna_text_34, m.heissInfo, false, UiEventType::HOME_HEISS);   // ohne Verdampfer: eine große Taste statt Heiß und Feucht
      break;
#endif
      taste(202, "flamme", 104, theme::ORANGE, TR_PROGRAM_DRY, &sauna_text_34, m.heissInfo, false, UiEventType::HOME_HEISS, m.empfohlen == 1);
      taste(202, "tropfen", 104, theme::BLAU, TR_PROGRAM_STEAM, &sauna_text_34, m.feuchtGesperrt ? TR_INFO_WATER_EMPTY : m.feuchtInfo, m.feuchtGesperrt, UiEventType::HOME_FEUCHT, m.empfohlen == 2);
      if (m.empfohlen) {   // Klebeband "Nächster" schräg über der rechten oberen Ecke der Kachel: Schatten, gelbe Fläche, Text (A8-Bitmaps, 45° vorgedreht)
        const int top = m.empfohlen == 2 ? 48 + 202 + 12 : 48, mx = 16 + INNEN - 32, my = top + 34;
        auto bild = [&](const char* name, int px, int dy, uint32_t color, lv_opa_t opa) {
          const lv_image_dsc_t* d = icons::find(name, px);
          if (!d) return;
          lv_obj_t* img = lv_image_create(root_);
          lv_image_set_src(img, d);
          lv_obj_set_pos(img, mx - px / 2, my - px / 2 + dy);
          lv_obj_set_style_image_recolor(img, col(color), 0); lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0); lv_obj_set_style_image_opa(img, opa, 0);
        };
        bild("band", 96, 2, 0x000000, LV_OPA_30);
        bild("band", 96, 0, theme::GELB, LV_OPA_90);
        lv_obj_t* img = lv_image_create(root_);
        lv_image_set_src(img, bandText());
        lv_obj_set_pos(img, mx - BAND_PX / 2, my - BAND_PX / 2);
        lv_obj_set_style_image_recolor(img, col(theme::FG), 0); lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
      }
      break;
    case State::WARTET_AUF_LUEFTUNG: {
      auto kurz = [&](const char* ic, uint32_t color, const char* titel, bool gesperrt, UiEventType ev) {   // Icon über dem Titel; beide Tasten teilen sich den Platz über dem Hinweis
        lv_obj_t* t = flex(c, INNEN, 84, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 4);
        lv_obj_set_flex_grow(t, 1);
        rahmen(t, theme::FG, 18); icon(t, ic, 56, color); label(t, titel, &sauna_text_34, theme::FG);
        if (gesperrt) abblenden(t); else klick(t, ev);
      };
#if HAS_STEAMER
      kurz("flamme", theme::ORANGE, TR_PROGRAM_DRY, false, UiEventType::HOME_HEISS);
      kurz("tropfen", theme::BLAU, TR_PROGRAM_STEAM, m.feuchtGesperrt, UiEventType::HOME_FEUCHT);
#else
      kurz("flamme", theme::ORANGE, TR_BUTTON_START_BIG, false, UiEventType::HOME_HEISS);
#endif
      lv_obj_t* h = flex(c, INNEN, LV_SIZE_CONTENT, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, 8);
      lv_obj_set_style_bg_color(h, col(theme::GELB_BLASS), 0); lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0); lv_obj_set_style_radius(h, 12, 0); lv_obj_set_style_pad_all(h, 12, 0);
      lv_obj_t* r1 = flex(h, INNEN - 24, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 8);
      icon(r1, "luefter", 28, theme::FG); label(r1, TR_VENT_NOT_VENTILATED, &sauna_text_19, theme::FG);
      lv_obj_t* r2 = flex(h, INNEN - 24, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 6);
      char t[40]; wartetText(v, t, sizeof t);
      icon(r2, "timer", 28, theme::FG); dyn_[WARTET] = label(r2, t, &sauna_text_19, theme::FG);
      lv_obj_t* r3 = flex(h, INNEN - 24, 52, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 8);
      lv_obj_t* k1 = flex(r3, 128, 52, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); rahmen(k1, theme::FG, 14); label(k1, TR_VENT_NOW, &sauna_text_16, theme::FG); klick(k1, UiEventType::HOME_LUEFTEN);
      lv_obj_t* k2 = flex(r3, 128, 52, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); rahmen(k2, 0x8A7A00, 14); label(k2, TR_BUTTON_SKIP, &sauna_text_16, theme::FG); klick(k2, UiEventType::HOME_SKIP);
      break;
    }
    case State::AUFHEIZEN: case State::BETRIEBSBEREIT:
      wertezeile();
      unten("aus", TR_BUTTON_OFF, 120, UiEventType::HOME_AUS);
      break;
    case State::LUEFTEN_NACHHEIZEN: {
      werteBereich();
      lv_obj_t* fan = flex(p, INNEN, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      icon(fan, "luefter", 88, theme::FG);
      lv_obj_t* z = flex(p, INNEN, LV_SIZE_CONTENT, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 6);
      lv_obj_t* r = flex(z, INNEN, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 8);
      icon(r, "timer", 44, theme::FG); dyn_[REST] = label(r, v.restzeit, numFont(100), zahl);
      char u[64]; snprintf(u, sizeof u, "%s · " TR_MAIN_OF_HOURS, TR_MAIN_HOURS_LEFT, v.gesamt);
      label(z, u, &sauna_text_16, theme::GRAU);
      dyn_[BAR_Z] = track(z, v.balkenZeit, theme::FG, true);
      klick(z, UiEventType::SOLL, 2);   // Tipp öffnet die Lüftdauer (Einstellung für den Nachlauf)
      lv_obj_t* t = flex(p, INNEN, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 8);
      icon(t, "thermo", 44, theme::FG); dyn_[IST_T] = label(t, v.istTemp, numFont(64), zahl); label(t, "°C", &sauna_text_34, zahl);
      p = c;
      unten(nullptr, TR_BUTTON_CANCEL, 140, UiEventType::HOME_ABBRECHEN);
      break;
    }
  }
}

// ---- Listen (Programm wählen, Werte, System) ----
void UiView::liste(const UiModel& m) {
  const bool kompakt = m.itemCount > 5;
  const int h = m.showStart ? 300 : 408;   // eine lange Liste endet mitten in einem Element: man sieht, dass es weitergeht
  lv_obj_t* l = flex(root_, INNEN, h, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_set_pos(l, 16, 48);
  scrollbar(l);
  liste_ = l;
  struct Sym { UiId id; const char* ic; uint32_t c; };
  static const Sym SYM[] = {{UiId::HOT, "flamme", theme::ORANGE}, {UiId::HUMID, "tropfen", theme::BLAU}, {UiId::FREE, "regler", theme::FG}, {UiId::VENT_NOW, "luefter", theme::FG},
    {UiId::VENT_ABORT, "luefter", theme::FG}, {UiId::PROGRAM, "regler", theme::FG}, {UiId::TIMER, "wecker", theme::FG}, {UiId::READY_AT, "wecker", theme::FG},
    {UiId::SYSTEM, "zahnrad", theme::FG}, {UiId::INFO, "wlan", theme::FG}, {UiId::WATER_FILLED, "blasen", theme::FG}, {UiId::TEMP, "thermo", theme::FG},
    {UiId::HUMIDITY, "blasen", theme::FG}, {UiId::DURATION, "timer", theme::FG}, {UiId::REMAINING, "timer", theme::FG}, {UiId::VENT_AFTER, "luefter", theme::FG},
    {UiId::VENT_DURATION, "luefter", theme::FG}, {UiId::AFTERHEAT, "thermo", theme::FG}, {UiId::SLEEP_AFTER, "licht-aus", theme::FG}, {UiId::CLOCK_OFF, "uhr", theme::FG},
    {UiId::BRIGHT_NORMAL, "licht", theme::FG}, {UiId::BRIGHT_DIM, "licht-gedimmt", theme::FG}, {UiId::RESTART, "aus", theme::FG}, {UiId::CHILD_LOCK, "schloss", theme::FG},
    {UiId::LIGHT_AFTER, "lampe", theme::FG}};
  for (int i = 0; i < m.itemCount; i++) {
    const UiItem& it = m.items[i];
    if (it.kind == 3) {   // Kacheln Heiß | Feucht, die gewählte farbig umrandet
      lv_obj_t* kr = flex(l, INNEN, 108, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 10);
      for (int sd = 0; sd < 2; sd++) {
        const bool gew = it.sel == sd + 1;
        const uint32_t fa = sd ? theme::BLAU : theme::ORANGE;
        lv_obj_t* k = flex(kr, (INNEN - 10) / 2, 84, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 4);
        rahmen(k, gew ? fa : 0xCFCFCF, 14);
        if (gew) { lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(k, col(sd ? 0xE2EAF7 : 0xFDEEDF), 0); }
        icon(k, sd ? "tropfen" : "flamme", 36, fa);
        label(k, sd ? TR_PROGRAM_STEAM : TR_PROGRAM_DRY, &sauna_text_19, gew ? theme::FG : theme::GRAU);
        klick(k, UiEventType::ITEM, 10 + sd);
      }
      continue;
    }
    if (it.kind == 4) {   // Taster (Neustart): breit, abgesetzt; scharf = gelb mit Rückfrage
      const bool scharf = it.level == 1;
      box(l, INNEN, 14);
      lv_obj_t* b = flex(l, INNEN, scharf ? 64 : 52, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 8);
      rahmen(b, scharf ? theme::GELB : theme::FG, 14);
      if (scharf) { lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(b, col(theme::GELB), 0); }
      icon(b, scharf ? "achtung" : "aus", 28, theme::FG);
      lv_obj_t* t = label(b, scharf ? TR_SETTING_RESTART_CONFIRM : it.label, &sauna_text_19, theme::FG);
      if (scharf) { lv_obj_set_width(t, 220); lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP); lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0); }
      klick(b, UiEventType::ITEM, i);
      if (!scharf) { lv_obj_t* h = label(l, TR_SETTING_TAP_TWICE, &sauna_text_16, theme::GRAU); lv_obj_set_width(h, INNEN); lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0); }
      continue;
    }
    lv_obj_t* r = flex(l, INNEN, kompakt ? 46 : 56, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 8);
    lv_obj_set_style_border_width(r, 1, 0); lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0); lv_obj_set_style_border_color(r, col(0xCFCFCF), 0);
    for (const Sym& s : SYM) if (s.id == it.id) { icon(r, s.ic, 28, s.c); break; }
    label(r, it.label, kompakt ? &sauna_text_19 : &sauna_text_24, theme::FG);
    spacer(r);
    if (it.kind == 1) schalter(r, it.sel != 0);
    else {
      label(r, it.value, kompakt ? &sauna_text_16 : &sauna_text_19, theme::GRAU);
      if (it.kind != 2) icon(r, "weiter", 28, theme::GRAU);   // Pfeil nur bei Untermenü/Aktion
    }
    if (it.level == 1 && it.enabled) { lv_obj_set_style_bg_color(r, col(theme::GELB), 0); lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0); lv_obj_set_style_radius(r, 10, 0); lv_obj_set_style_pad_hor(r, 8, 0); }   // Warnzeile (Wasser aufgefüllt)
    if (it.kind == 2) {}   // reine Anzeige: nicht antippbar, nicht abgeblendet
    else if (!it.enabled) abblenden(r); else klick(r, UiEventType::ITEM, i);
  }
  if (m.showStart) {
    lv_obj_t* s = flex(root_, INNEN, 64, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_pos(s, 16, 380); rahmen(s, theme::FG, 18);
    label(s, TR_BUTTON_START, &sauna_text_24, theme::FG);
    klick(s, UiEventType::START);
  }
}

// ---- Wert-Dialog: Ring (240 px) mit Kreisgeste, Plus/Minus (Dauerdruck wiederholt), Fertig ----
// Kreisgeste (relativ wie ein Drehrad): der Finger kreist irgendwo in der Fläche um die Ringmitte, jeder Winkelschritt entspricht einem Plus/Minus
// (Uhrzeigersinn = Plus). Der Winkel je Schritt ist 270° / Schrittzahl, der Knopf läuft also etwa mit dem Finger mit.
namespace { const int DIAL_CX = 160, DIAL_CY = 172; }

void UiView::setDlgValue(const char* v) {
  char num[12]; const char* unit = "";
  snprintf(num, sizeof num, "%s", v);
  char* sp = strchr(num, ' ');
  if (sp) { *sp = 0; unit = v + (sp - num) + 1; }
  bool zahl = num[0] != 0;
  for (const char* c = num; *c; c++) if (!strchr("0123456789:.-%", *c)) zahl = false;   // die Zahlenschriften haben nur diese Zeichen
  const lv_font_t* nf = !zahl ? &sauna_text_34 : strlen(num) > 4 ? &sauna_num_48 : &sauna_num_64;
  lv_label_set_text(dlgValue_, num);
  lv_obj_set_style_text_font(dlgValue_, nf, 0);
  lv_label_set_text(dlgUnit_, unit);
  int pb = nf->base_line - sauna_text_34.base_line;   // Einheit auf die Grundlinie der Zahl
  lv_obj_set_style_pad_bottom(dlgUnit_, pb > 0 ? pb : 0, 0);
}

void UiView::setDlgInfo(const UiModel& m) {   // Erklärung statt "Im Kreis wischen"; eine Zeile rückt unter den Ringknopf
  if (!dlgHint_ || !m.dlgInfo[0][0]) return;
  const bool zwei = m.dlgInfo[1][0];
  lv_label_set_text_fmt(dlgHint_, zwei ? "%s\n%s" : "%s", m.dlgInfo[0], m.dlgInfo[1]);
  lv_obj_set_width(dlgHint_, W); lv_obj_set_pos(dlgHint_, 0, zwei ? 258 : 278);
}

void UiView::onDial(lv_event_t* e) {
  UiView* self = (UiView*)lv_obj_get_user_data(lv_screen_active());
  if (self) self->dial(lv_event_get_code(e));
}

void UiView::dial(lv_event_code_t c) {
  if (!arc_) return;
  if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    gestOk_ = false;
    lv_obj_remove_state(arc_, LV_STATE_USER_1);
    if (dlgHint_) lv_obj_remove_flag(dlgHint_, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  if (c != LV_EVENT_PRESSED && c != LV_EVENT_PRESSING) return;
  if (c == LV_EVENT_PRESSED) {
    gestOk_ = false; gestAcc_ = 0;
    lv_obj_add_state(arc_, LV_STATE_USER_1);   // Ring dicker, Knopf größer: man sieht, dass man gerade am Rad dreht
    if (dlgHint_) lv_obj_add_flag(dlgHint_, LV_OBJ_FLAG_HIDDEN);
  }
  lv_indev_t* in = lv_indev_active();
  if (!in) return;
  lv_point_t p; lv_indev_get_point(in, &p);
  const float dx = p.x - DIAL_CX, dy = p.y - DIAL_CY;
  if (dx * dx + dy * dy < 28 * 28) { gestOk_ = false; return; }   // zu nah an der Mitte: Winkel unbestimmt
  const float a = atan2f(dx, -dy) * 57.29578f;                  // 0° oben, im Uhrzeigersinn positiv
  if (gestOk_) {
    float d = a - gestA_;
    if (d > 180) d -= 360; else if (d < -180) d += 360;
    gestAcc_ += d;
  }
  gestA_ = a; gestOk_ = true;
  float per = prev_.dlgSteps > 0 ? 270.0f / prev_.dlgSteps : 30.0f;
  if (per < 3.0f) per = 3.0f; else if (per > 36.0f) per = 36.0f;
  int n = (int)(gestAcc_ / per);
  if (!n) return;
  gestAcc_ -= n * per;
  int k = n < 0 ? -n : n; if (k > 8) k = 8;   // Warteschlange schonen
#if HAS_HAPTIC
  drehSchritt_ = lv_tick_get() | 1;
#endif
  for (int i = 0; i < k; i++) emit(n > 0 ? UiEventType::PLUS : UiEventType::MINUS);
}

void UiView::dialog(const UiModel& m) {
  const uint32_t farbe = m.dlgColor == UiColor::ORANGE ? theme::ORANGE : m.dlgColor == UiColor::BLAU ? theme::BLAU : theme::FG;
  lv_obj_t* a = lv_arc_create(root_);
  lv_obj_set_size(a, 240, 240); lv_obj_set_pos(a, 40, 52);
  lv_arc_set_rotation(a, 135); lv_arc_set_bg_angles(a, 0, 270); lv_arc_set_range(a, 0, 100); lv_arc_set_value(a, m.dlgFill);
  lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);   // bedient wird über die Gestenfläche, nicht über den Arc selbst
  lv_obj_set_style_arc_width(a, 10, LV_PART_MAIN); lv_obj_set_style_arc_color(a, col(0xECECEC), LV_PART_MAIN);
  lv_obj_set_style_arc_width(a, 10, LV_PART_INDICATOR); lv_obj_set_style_arc_color(a, col(farbe), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_MAIN); lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(a, 18, (lv_style_selector_t)LV_PART_MAIN | LV_STATE_USER_1); lv_obj_set_style_arc_width(a, 18, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_USER_1);
  lv_obj_set_style_bg_opa(a, LV_OPA_COVER, LV_PART_KNOB); lv_obj_set_style_bg_color(a, col(farbe), LV_PART_KNOB);   // Knopf als Griff, immer sichtbar
  lv_obj_set_style_pad_all(a, 4, LV_PART_KNOB); lv_obj_set_style_pad_all(a, 7, (lv_style_selector_t)LV_PART_KNOB | LV_STATE_USER_1);
  arc_ = a;
#if HAS_HAPTIC
  drehSchritt_ = 0;
#endif
  lv_obj_t* g = box(root_, 288, 252);   // Gestenfläche über dem Ring, unterhalb der Leiste, über den Tasten endend
  lv_obj_set_pos(g, 16, 44);
  lv_obj_add_flag(g, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(g, onDial, LV_EVENT_ALL, nullptr);
  lv_obj_t* row = flex(root_, 240, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, 6);
  lv_obj_set_pos(row, 40, 150);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
  dlgValue_ = label(row, "", &sauna_num_64, theme::FG);
  dlgUnit_ = label(row, "", &sauna_text_34, theme::FG);
  setDlgValue(m.dlgValue);
  dlgHint_ = label(root_, TR_MAIN_SWIPE_CIRCLE, &sauna_text_16, theme::GRAU);
  lv_obj_set_width(dlgHint_, 240); lv_obj_set_style_text_align(dlgHint_, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(dlgHint_, 40, 262);
  setDlgInfo(m);
  for (int i = 0; i < 2; i++) {
    const bool plus = i == 1;
    lv_obj_t* b = flex(root_, 120, 88, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_pos(b, plus ? 184 : 16, 304); rahmen(b, theme::FG, 14);
    icon(b, plus ? "plus" : "minus", 36, theme::FG);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    druckStil(b, false);
    intptr_t c = code(plus ? UiEventType::PLUS : UiEventType::MINUS);
    lv_obj_add_event_cb(b, onPress, LV_EVENT_PRESSED, (void*)c);
    lv_obj_add_event_cb(b, onPress, LV_EVENT_LONG_PRESSED_REPEAT, (void*)c);
  }
  lv_obj_t* f = flex(root_, INNEN, 56, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_pos(f, 16, 404); rahmen(f, theme::FG, 14);
  label(f, TR_BUTTON_DONE, &sauna_text_24, theme::FG);
  klick(f, UiEventType::FERTIG);
}

// ---- Uhrzeit-Dialog (Zeitstart): zwei Spalten Stunde und Minute, Plus über und Minus unter der Zahl ----
void UiView::zeitDialog(const UiModel& m) {
  for (int sp = 0; sp < 2; sp++) {   // 0 Stunde, 1 Minute
    const int x = sp ? 176 : 16;
    for (int i = 0; i < 2; i++) {
      const bool plus = i == 0;
      lv_obj_t* b = flex(root_, 128, 96, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      lv_obj_set_pos(b, x, plus ? 56 : 252); rahmen(b, theme::FG, 14);
      icon(b, plus ? "plus" : "minus", 36, theme::FG);
      lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
      druckStil(b, false);
      intptr_t c = code(UiEventType::ZEIT, sp * 2 + (plus ? 0 : 1));
      lv_obj_add_event_cb(b, onPress, LV_EVENT_PRESSED, (void*)c);
      lv_obj_add_event_cb(b, onPress, LV_EVENT_LONG_PRESSED_REPEAT, (void*)c);
    }
    lv_obj_t* z = flex(root_, 128, 90, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_pos(z, x, 156);
    char t[4] = {m.dlgValue[sp ? 3 : 0], m.dlgValue[sp ? 4 : 1], 0};
    (sp ? zeitM_ : zeitH_) = label(z, t, &sauna_num_64, theme::FG);
  }
  lv_obj_t* k = flex(root_, 32, 90, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_pos(k, 144, 156);
  label(k, ":", &sauna_num_64, theme::FG);
  lv_obj_t* f = flex(root_, INNEN, 56, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_pos(f, 16, 404); rahmen(f, theme::FG, 14);
  label(f, TR_BUTTON_DONE, &sauna_text_24, theme::FG);
  klick(f, UiEventType::FERTIG);
}

// ---- Info: nur Anzeige; die zum Leistensymbol gehörende Zeile wird sichtbar gescrollt ----
void UiView::info(const UiModel& m) {
  lv_obj_t* l = flex(root_, INNEN, 416, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_set_pos(l, 16, 48);
  scrollbar(l);
  lv_obj_t* fokus = nullptr;
  for (int i = 0; i < m.itemCount; i++) {
    const UiItem& it = m.items[i];
    lv_obj_t* r = flex(l, INNEN, 46, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_border_width(r, 1, 0); lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0); lv_obj_set_style_border_color(r, col(0xCFCFCF), 0);
    label(r, it.label, &sauna_text_19, theme::FG);
    spacer(r);
    label(r, it.value, &sauna_text_19, it.level == 2 ? theme::ROT : it.level == 1 ? WARN_TEXT : theme::GRAU);
    if (it.enabled) klick(r, UiEventType::ITEM, i);   // nur die Zeile "Wasser leer" ist antippbar (Wasser aufgefüllt bestätigen)
    if (i == m.infoFokus) fokus = r;
  }
  lv_obj_update_layout(l);
  if (fokus) lv_obj_scroll_to_view(fokus, LV_ANIM_OFF);
}

// ---- Code-Eingabe der Kindersicherung: Vollbild, Abbrechen oben links, vier Punkte, Ziffernfeld ----
void UiView::pinSeite(const UiModel& m) {
  lv_obj_t* x = flex(root_, 56, 48, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_pos(x, 0, 0);
  icon(x, "schliessen", 28, theme::FG);
  klick(x, UiEventType::BACK);
  auto mitte = [this](const char* t, const lv_font_t* f, int y, uint32_t c) {
    lv_obj_t* l = label(root_, t, f, c);
    lv_obj_set_width(l, W); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(l, 0, y);
    return l;
  };
  mitte(m.title, &sauna_text_24, 32, theme::FG);
  pinSub_ = label(root_, "", &sauna_text_16, theme::GRAU);   // bei Fehler als gelbes Schild, deshalb nur so breit wie der Text
  lv_obj_set_style_pad_hor(pinSub_, 12, 0); lv_obj_set_style_pad_ver(pinSub_, 1, 0);
  lv_obj_set_style_radius(pinSub_, 10, 0); lv_obj_set_style_bg_color(pinSub_, col(theme::GELB), 0);
  lv_obj_align(pinSub_, LV_ALIGN_TOP_MID, 0, 63);
  pinPunkte_ = box(root_, 138, 18);
  lv_obj_set_pos(pinPunkte_, 91, 89);
  const bool gesperrt = m.pinSperreSek != 0;
  for (int i = 0; i < 4; i++) {
    lv_obj_t* p = box(pinPunkte_, 18, 18);
    lv_obj_set_pos(p, i * 40, 0);
    rahmen(p, gesperrt ? HELLGRAU : theme::FG, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_color(p, col(theme::FG), 0);
  }
  for (int i = 0; i < 12; i++) {
    if (i == 9) continue;
    lv_obj_t* k = flex(root_, 90, 78, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_pos(k, 16 + (i % 3) * 99, 128 + (i / 3) * 87);
    const uint32_t c = gesperrt ? HELLGRAU : theme::FG;
    rahmen(k, c, 14);
    const int taste = i < 9 ? i + 1 : i == 10 ? 0 : 10;
    if (taste == 10) icon(k, "zurueck", 36, c);
    else { char z[2] = {(char)('0' + taste), 0}; label(k, z, &sauna_text_34, c); }
    if (!gesperrt) {   // zählt schon beim Aufsetzen: beim schnellen Tippen geht kein Druck durch leichtes Verrutschen verloren
      lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
      druckStil(k, false);
      lv_obj_add_event_cb(k, onPress, LV_EVENT_PRESSED, (void*)code(UiEventType::PIN, taste));
    }
  }
  if (gesperrt) {
    lv_obj_t* h = flex(root_, 240, 130, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, 8);
    lv_obj_set_pos(h, 40, 230);
    lv_obj_set_style_bg_color(h, col(theme::GELB), 0); lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0); lv_obj_set_style_radius(h, 14, 0);
    label(h, TR_MAIN_LOCKED, &sauna_text_24, theme::FG);
    pinZeit_ = label(h, "", &sauna_num_48, theme::FG);
  }
  pinNachfuehren(m);
}

void UiView::pinNachfuehren(const UiModel& m) {
  const bool neuerFehler = m.pinFehler && !(prev_.screen == UiScreen::PIN && prev_.pinFehler);
  for (int i = 0; i < 4; i++) lv_obj_set_style_bg_opa(lv_obj_get_child(pinPunkte_, i), i < m.pinLen ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  setzeText(pinSub_, m.pinSperreSek ? "" : m.dlgLabel);
  lv_obj_set_style_text_color(pinSub_, col(m.pinFehler ? theme::FG : theme::GRAU), 0);
  lv_obj_set_style_bg_opa(pinSub_, m.pinFehler && !m.pinSperreSek ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  if (pinZeit_) { char t[8]; snprintf(t, sizeof t, "%u:%02u", m.pinSperreSek / 60u, m.pinSperreSek % 60u); setzeText(pinZeit_, t); }
  if (neuerFehler && !m.pinSperreSek) {   // Punkte wackeln
    lv_anim_t a; lv_anim_init(&a);
    lv_anim_set_var(&a, pinPunkte_); lv_anim_set_values(&a, 79, 103);
    lv_anim_set_duration(&a, 60); lv_anim_set_playback_duration(&a, 60); lv_anim_set_repeat_count(&a, 3);
    lv_anim_set_exec_cb(&a, [](void* o, int32_t v) { lv_obj_set_x((lv_obj_t*)o, v); });
    lv_anim_set_completed_cb(&a, [](lv_anim_t* an) { lv_obj_set_x((lv_obj_t*)an->var, 91); });
    lv_anim_start(&a);
  }
  prev_ = m;
}

// ---- Meldung (Toast): kurz, zeitlich begrenzt (Zeitsteuerung im UiController) ----
void UiView::toast(const UiModel& m) {
  if (!m.message[0]) return;
  lv_obj_t* t = flex(root_, 288, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_align(t, LV_ALIGN_BOTTOM_MID, 0, -72);   // über der unteren Taste, wie in der Web-UI
  lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);   // Tipps gehen an das Darunterliegende
  const uint32_t grund = m.messageArt == MsgArt::STOERUNG ? theme::ROT : m.messageArt == MsgArt::WARNUNG ? theme::GELB : theme::FG;
  lv_obj_set_style_bg_color(t, col(grund), 0); lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0); lv_obj_set_style_radius(t, 12, 0); lv_obj_set_style_pad_all(t, 10, 0);
  lv_obj_t* l = label(t, m.message, &sauna_text_19, m.messageArt == MsgArt::WARNUNG ? theme::FG : 0xFFFFFF);
  lv_obj_set_width(l, 268); lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_move_foreground(t);
}

void UiView::otaBildschirm(bool an) {
  if (!an) { if (ota_) { lv_obj_delete(ota_); ota_ = nullptr; } return; }
  if (ota_) return;
  ota_ = lv_obj_create(lv_layer_sys());
  lv_obj_remove_style_all(ota_);
  lv_obj_set_size(ota_, theme::WIDTH, 480);
  lv_obj_add_flag(ota_, LV_OBJ_FLAG_CLICKABLE);   // fängt Tipps ab
  lv_obj_set_style_bg_color(ota_, lv_color_white(), 0); lv_obj_set_style_bg_opa(ota_, LV_OPA_COVER, 0);
  // Symbol: Pfeil in eine Ablage (Linien, ohne Bitmap und ohne Transformation)
  static const lv_point_precise_t SCHAFT[] = {{160, 110}, {160, 200}}, SPITZE[] = {{125, 165}, {160, 200}, {195, 165}},
                                  ABLAGE[] = {{100, 200}, {100, 240}, {220, 240}, {220, 200}};
  auto linie = [this](const lv_point_precise_t* p, int n) {
    lv_obj_t* l = lv_line_create(ota_);
    lv_line_set_points(l, p, n);
    lv_obj_set_style_line_width(l, 10, 0); lv_obj_set_style_line_rounded(l, true, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(theme::ORANGE), 0);
  };
  linie(SCHAFT, 2); linie(SPITZE, 3); linie(ABLAGE, 4);
  auto text = [this](const char* t, const lv_font_t* f, int y, lv_color_t c) {
    lv_obj_t* l = lv_label_create(ota_);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f, 0); lv_obj_set_style_text_color(l, c, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
  };
  text(TR_UPDATE_RUNNING, &sauna_text_34, 280, lv_color_black());
  text(TR_UPDATE_OTA, &sauna_text_18, 334, lv_color_hex(0x777777));
  text(TR_UPDATE_REBOOT, &sauna_text_18, 362, lv_color_hex(0x777777));
}
}  // namespace sauna
