#include "lvgl_ui.h"
#if FEATURE_DISPLAY
#include <Arduino.h>
#include "lvgl.h"
#include "display_st7796.h"
#include "touch_gt911.h"
#include "log.h"
#include "ui_view.h"
#include "diag.h"
#include "haptic_drv2605.h"

static UiRunner* runner = nullptr;
static sauna::UiView view;
static bool ready = false;
static uint8_t lastBl = 255;
static volatile bool otaAn = false;
static const uint32_t OTA_MAX_MS = 120000;   // abgebrochener Upload ohne Ende-Meldung: Bildschirm wieder freigeben
static const int PUFFER_ZEILEN = 20;   // Teilpuffer 320 x 20 x 2 B = 12,8 KB; bewusst nicht kleiner

// LVGL-Assert (z. B. kein Speicher): Zeile ins Log, dann Neustart. Vorher hing der ui-Task in while(1), Display und Web-UI standen still.
// Nach dem Neustart übernimmt der Controller ein laufendes Programm (adopt).
extern "C" void lvglAssertFailed(void) {
  Con.printf("# display: LVGL-Fehler (Heap frei %u B, größter Block %u B), Neustart\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  delay(200);
  ESP.restart();
}

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  const int w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  diag::uiStage = 30;
  lv_draw_sw_rgb565_swap(px, (uint32_t)w * h);   // LVGL liefert Little-Endian, der ST7796S erwartet High-Byte zuerst
  diag::uiStage = 31;
  st7796::write(a->x1, a->y1, a->x2, a->y2, (const uint16_t*)px);
  diag::uiStage = 32;
  lv_display_flush_ready(d);
}

// Touch-Diagnose: je Tipp eine Logzeile nach der Auswertung durch LVGL
static struct { bool offen; int x, y; uint32_t t0, dauer, reb0, reb1, klick0; int ziel0, ziel; bool geschluckt, pin; } tipp = {};

static int zielAn(int x, int y) { lv_point_t p = {x, y}; lv_obj_t* o = lv_indev_search_obj(lv_screen_active(), &p); return o ? sauna::UiView::clickCode(o) : -1; }
static bool pinZiel(int z) { return z >= 0 && (sauna::UiEventType)(z >> 8) == sauna::UiEventType::PIN; }
static void zielText(int z, char* b, size_t n) { if (z < 0) snprintf(b, n, "-"); else if (pinZiel(z)) snprintf(b, n, "pin"); else snprintf(b, n, "%s %d", sauna::uiEventName((sauna::UiEventType)(z >> 8)), z & 0xFF); }

static void tippAuswerten() {
  if (!tipp.offen) return;
  tipp.offen = false;
  bool klick = sauna::UiView::clicks() != tipp.klick0;
  char z0[24], z[24]; zielText(tipp.ziel0, z0, sizeof z0); zielText(tipp.ziel, z, sizeof z);
  if (tipp.pin || view.pinSichtbar() || pinZiel(tipp.ziel0) || pinZiel(tipp.ziel)) tipp.x = tipp.y = -1;   // Code nicht über Koordinaten verraten
  Con.printf("# touch: %d,%d %lu ms ziel=%s/%s klick=%s neuaufbau=%lu%s\n", tipp.x, tipp.y, (unsigned long)tipp.dauer, z0, z, klick ? "ja" : "NEIN",
             (unsigned long)(tipp.reb1 - tipp.reb0), tipp.geschluckt ? " (geschluckt: Wecken)" : "");
}

static void touchRead(lv_indev_t*, lv_indev_data_t* data) {
  static bool was = false, geschluckt = false;
  int x, y;
  diag::uiStage = 40;
  bool down = gt911::read(x, y);
  diag::uiStage = 41;
  if (down && !was && runner) {
    geschluckt = runner->panelTastenGesperrt();   // Weck-Touch (oder Tipp kurz danach): LVGL sieht ihn bis zum Loslassen gar nicht, also kein Druck-Stil
    sauna::UiEvent e; e.type = sauna::UiEventType::TOUCH; runner->post(e);   // weckt das Display / setzt den Leerlauf zurück
  }
  if (down && !was) { tipp.x = x; tipp.y = y; tipp.t0 = millis(); tipp.reb0 = view.rebuilds(); tipp.geschluckt = geschluckt; tipp.ziel0 = zielAn(x, y); tipp.pin = view.pinSichtbar(); }
  if (!down && was) {   // Loslassen: Ziel ist das von LVGL gedrückte Objekt; ob CLICKED kam, zeigt sich nach lv_timer_handler
    tipp.dauer = millis() - tipp.t0; tipp.reb1 = view.rebuilds(); tipp.klick0 = sauna::UiView::clicks();
    tipp.ziel = zielAn(x, y);   // Ziel unter der Loslassposition (Ansicht kann inzwischen neu aufgebaut sein)
    tipp.offen = true;
  }
  if (!down) geschluckt = false;
  was = down;
  data->point.x = x; data->point.y = y;
  data->state = down && !geschluckt ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void onViewEvent(const sauna::UiEvent& e, void*) { if (runner) runner->post(e); }

void lvglUiBegin(UiRunner& ui) {
  runner = &ui;
  if (!st7796::begin()) { Con.printf("# display: ST7796S nicht verfügbar, läuft ohne Display\n"); return; }
  if (!gt911::begin()) Con.printf("# display: GT911 antwortet nicht (Touch aus, Anzeige läuft)\n");
#if HAS_HAPTIC
  haptic::begin();
#endif
  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  void* buf = malloc(320 * PUFFER_ZEILEN * 2);
  if (!buf) { Con.printf("# display: kein Speicher für den Zeichenpuffer\n"); return; }
  lv_display_t* d = lv_display_create(320, 480);
  lv_display_set_buffers(d, buf, nullptr, 320 * PUFFER_ZEILEN * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, touchRead);
  view.build(lv_screen_active(), onViewEvent, nullptr);
#if HAS_HAPTIC
  view.setHaptic(haptic::play);
#endif
  ready = true;
  Con.printf("# display: LVGL bereit (Heap frei %u B)\n", (unsigned)ESP.getFreeHeap());
}

void lvglUiOta(bool an) { otaAn = an; }

void lvglUiLoop() {
  if (!ready) return;
  static bool otaDa = false;
  static uint32_t otaSeit = 0;
  if (otaAn != otaDa) {
    otaDa = otaAn; otaSeit = millis();
    view.otaBildschirm(otaDa);
    if (otaDa) st7796::setBacklight(100); else lastBl = 255;   // auch aus dem Ruhezustand sichtbar
  }
  if (otaDa && millis() - otaSeit > OTA_MAX_MS) otaAn = false;
  static uint32_t lastModel = 0;
  uint32_t now = millis();
  if (now - lastModel >= 50) {   // Modell mit 20 Hz abgleichen, LVGL selbst häufiger bedienen
    lastModel = now;
    sauna::UiModel m;
    diag::uiStage = 20;
    runner->getPanelModel(m);
    diag::uiStage = 21;
    view.update(m);
    diag::uiStage = 22;
    diag::uiRebuilds = view.rebuilds(); diag::uiInPlace = view.inPlace();
    if (!otaDa && m.backlight != lastBl) { lastBl = m.backlight; st7796::setBacklight(m.backlight); }
  }
  diag::uiStage = 25;
  lv_timer_handler();
  diag::uiStage = 26;
  tippAuswerten();
  diag::uiHeapSample();
  diag::uiLoops = diag::uiLoops + 1;
}
#endif
