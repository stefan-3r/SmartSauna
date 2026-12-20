#pragma once
#include "lvgl.h"

// Liniensymbole der Web-UI als A8-Bitmaps (aus den Web-UI-Symbolen erzeugt). Einfärben per image_recolor.
namespace sauna { namespace icons {
const lv_image_dsc_t* find(const char* name, int px);   // nullptr, wenn es das Symbol in dieser Größe nicht gibt
}}  // namespace sauna::icons
