#pragma once
// GT911 (I2C, kapazitiv, bis 5 Punkte). Liefert nur den ersten Punkt in Displaykoordinaten (320x480 Hochformat).
// Achsenlage und Auflösung der Waveshare-Konfiguration sind am Gerät zu prüfen (ggf. swap/flip in touch_gt911.cpp).
namespace gt911 {
bool begin();
bool read(int& x, int& y);   // true: Berührung aktiv
}
