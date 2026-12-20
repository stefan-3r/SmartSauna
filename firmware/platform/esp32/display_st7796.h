#pragma once
#include <stdint.h>

// ST7796S-Treiber (SPI), 320x480 Hochformat, RGB565. Nur Initialisierung, Fenster setzen und Pixel schieben (docs/de/architektur.md: Treiber = flush_cb + Backlight).
// Die Init-Folge stammt aus dem gängigen ST7796-Treiber (TFT_eSPI) und ist NICHT am Waveshare-Modul geprüft: vor der ersten Inbetriebnahme gegen die Waveshare-Demo vergleichen.
namespace st7796 {
bool begin();                                                                       // false: Pins/SPI nicht nutzbar
void write(int x1, int y1, int x2, int y2, const uint16_t* rgb565Swapped);          // Bytes bereits in Übertragungsreihenfolge (High-Byte zuerst)
void setBacklight(uint8_t percent);                                                 // 0 = aus
}
