#pragma once
#include "config.h"
#include "ui_runner.h"

#if FEATURE_DISPLAY
// LVGL-Frontend (Display + Touch). Läuft im ui-Task und sonst nirgends; spricht mit dem UI-Kern nur über UiRunner (post/getPanelModel).
// Ein fehlendes oder defektes Display blockiert nichts (docs/de/architektur.md): begin meldet den Fehler und lässt die Firmware ohne Display laufen.
void lvglUiBegin(UiRunner& ui);
void lvglUiLoop();            // alle ~5 ms aufrufen
#else
inline void lvglUiBegin(UiRunner&) {}
inline void lvglUiLoop() {}
#endif
