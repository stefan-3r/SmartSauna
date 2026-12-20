#pragma once
#include "lvgl.h"

// Schriften (Montserrat Medium, Teilmenge mit Umlauten, ß, °, ·): erzeugt mit lv_font_conv.
// sauna_text_*: Text (0x20-0x7E, äöüÄÖÜß, °, ·, …); sauna_num_*: nur Ziffern, ": . - % ° C h" und Leerzeichen.
extern "C" {
LV_FONT_DECLARE(sauna_text_16) LV_FONT_DECLARE(sauna_text_18) LV_FONT_DECLARE(sauna_text_19) LV_FONT_DECLARE(sauna_text_24) LV_FONT_DECLARE(sauna_text_34)
LV_FONT_DECLARE(sauna_num_28) LV_FONT_DECLARE(sauna_num_36) LV_FONT_DECLARE(sauna_num_48) LV_FONT_DECLARE(sauna_num_68) LV_FONT_DECLARE(sauna_num_64)
LV_FONT_DECLARE(sauna_num_76) LV_FONT_DECLARE(sauna_num_92) LV_FONT_DECLARE(sauna_num_100)
}
