#pragma once
#include <stdint.h>

// Design-Tokens (docs/de/ui.md). Gemeinsam für Display (LVGL) und Web-UI; Maße bei 320 px Breite.
namespace sauna { namespace theme {
constexpr uint32_t BG = 0xFFFFFF, FG = 0x000000, GRAU = 0x8A8A8A, GRAU_RAHMEN = 0xCCCCCC;
constexpr uint32_t ORANGE = 0xE8741A;   // Wärme (Ofen, Temperatur)
constexpr uint32_t BLAU = 0x1F6FD1;     // Feuchte
constexpr uint32_t GELB = 0xF2C200;     // Achtung (Fläche mit schwarzem Inhalt)
constexpr uint32_t GELB_BLASS = 0xFFF3C4;  // Vorgemerktes ohne Warnung: Zeitstart-Chip, Warten aufs Lüften
constexpr uint32_t ROT = 0xD33030;      // Störung (Statusleiste, weiße Schrift)
constexpr uint16_t WIDTH = 320, HEIGHT = 480;   // Hochformat
constexpr uint8_t FONT_HAUPT = 100, FONT_IST = 92, FONT_NEBEN = 48, FONT_ZIEL = 24, FONT_RESTZEIT_KLEIN = 28, FONT_FEUCHTE_HEISS = 36, FONT_ZIEL_KLEIN = 19;
constexpr uint8_t TASTE_MM = 12;        // Mindestgröße der Tasten
}}  // namespace sauna::theme
