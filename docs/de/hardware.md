# Hardware

Aufbau und gesicherte Messwerte. Platine: `docs/de/platine.md`, Bauteilmaße: `docs/de/bauteilmasse.md`, Gehäuse: `docs/de/gehaeuse.md`.

## Anlage
- Saunaofen Harvia Combi (Modell nicht notiert), Steuerung Harvia Griffin (vermutlich Combi CG170C, unbestätigt). Leistungseinheit (LE) schaltet 400 V und enthält den Übertemperaturschutz; sie bleibt unangetastet.
- Bedienteil (BT) und LE sind über 4 Leitungen verbunden: GND, +13 V, RS-485 A/B (Bus-Protokoll: `docs/de/protokoll.md`).

## Bus-Anschluss
Der RJ10-Stecker (4P4C) zur Leistungseinheit führt vier Signale:

| RJ10-Kontakt (1 = rechts) | Signal |
|---|---|
| 1 | +13 V (nur fürs Griffin gedacht, bei SmartSauna unbeschaltet) |
| 2 | A (RS-485) |
| 3 | B (RS-485) |
| 4 | GND |

Die Masse des ESP hängt immer am GND-Kontakt. Beim USB-Flashen den Bus abziehen: Die USB-Masse würde sonst B gegen GND kurzschließen.

**Pegel (gemessen):** LE ohne Bedienteil: A ≈ 1,1 V, B ≈ 0,2 V gegen GND (A−B ≈ +0,9 V, Bias ca. 6,7 kΩ), +13 V: 13,3 V; mit Griffin: +13 V: 12,2–12,5 V, A−B ≈ 0,06 V. Das Griffin sendet ca. ±4,5 V (A−B). Die LE versorgt +13 V auch ohne Bedienteil. Strom und Spannungseinbruch: `docs/de/platine.md` (Versorgung).

## Sendekette
- **Senden:** SN75176BP (DIP-8, 5 V), DI = GPIO17, DE und /RE gebrückt = GPIO26 (100 kΩ nach GND: Start im Empfang), je 22 Ω in A und B, 100 nF + 10 µF an VCC. Das Datenblatt verlangt ≥ 4,75 V; das Netzteil auf 5,1–5,2 V gibt Reserve.
- **Empfangen:** RO des 75176 → **74HC4049** (invertierend, VCC 3,3 V) → GPIO16; die Firmware liest daher mit `BUS_HW_RX_INVERT=1`. Der 4049 schützt den ESP vor 5 V und übernimmt auch Pegelanpassung für den Eingang IN1 der Reserve-Leiste.
- Kein Abschluss, kein eigener Bias (die LE biast). Keine Bus-Versorgung der Platine: **5 V vom Hutschienennetzteil HDR-15-5** (J3, `docs/de/platine.md`).
- Pins (`firmware/include/config.h`): Bus RX 16, TX 17, DE 26.

## Display: Waveshare 3.5inch RPi LCD (F), SKU 30896
3,5" IPS 320×480, ST7796S (SPI) und GT911 (I²C, 5-Punkt), gehärtetes Glas, 5 V Versorgung, Logik 3,3 V; Glas 61,00 × 92,44 mm, Modul 85 × 56 mm, Standoffs 8 mm, Lochbild 58 × 49 mm (Maßskizzen `docs/img/display-30896-*.jpg`, Datenblatt/Wiki/3D-Modell Herstellerdatenblatt). Gewählt wurde ein SPI-Display am klassischen ESP32, weil integrierte Waveshare-Boards (4,3B, 5B) nur einen Buspegel aktiv treiben, keine freien GPIOs haben und DSI-/RGB-Displays den ESP32-S3/P4 verlangen. Backlight direkt per 3,3-V-PWM.

| Pin am Modul | Signal | Kabelfarbe | D1-mini32-Pin |
|---|---|---|---|
| 1 | TP_RST | lila | IO33 |
| 2 | TP_INT | gelb | IO14 |
| 3 | TP_SCL | blau | IO22 |
| 4 | TP_SDA | grau | IO21 |
| 5 | LCD_BL | braun | IO32 (PWM) |
| 6 | LCD_RST | lila | IO27 |
| 7 | LCD_DC | weiß | IO25 |
| 8 | LCD_CS | grün | IO5 |
| 9 | SCLK | orange | IO18 |
| 10 | MOSI | gelb | IO23 |
| 11 | MISO | blau | IO19 (im Code gesetzt, nicht gebraucht) |
| 12 | GND | schwarz | GND |
| 13 | VCC | rot | 5V |

Pin 1 = TP_RST (Siebdruck am Modul, von links nach rechts); Farben doppelt, durch die Position am Stecker unterscheiden.

D1-mini32-Pinout (Ansicht von oben, Antenne oben, USB unten;):
```
     außen  innen            innen  außen
  1   GND    RST  ┃        ┃ TXD    GND
  2   NC     SVP  ┃        ┃ RXD    IO27
  3   SVN    IO26 ┃        ┃ IO22   IO25
  4   IO35   IO18 ┃  D1    ┃ IO21   IO32
  5   IO33   IO19 ┃  mini  ┃ IO17   TDI
  6   IO34   IO23 ┃  32    ┃ IO16   IO4
  7   IO14   IO5  ┃        ┃ GND    IO0
  8   NC     3V3  ┃        ┃ 5V     IO2
  9   SD2    TCK  ┃        ┃ TDO    SD1
 10   CMD    SD3  ┃        ┃ SDD    CLK
```
Meiden: IO0/2/12/15 (Strapping), 6–11 (Flash), IO35 (auf D32-Boards am Akku-Teiler), ADC2-Pins mit WLAN. 34–39 sind nur Eingang.

## Platine
- **J2** (1×13): Display in der Reihenfolge der Tabelle (Pin 1 = TP_RST … Pin 13 = VCC); **J4** Pogo-Pins mit eigener Nummerierung; Kabelfarben auf der Rückseite.
- **J5** (1×8, nur Löcher): 1 GND, 2 3V3, 3 5V, 4 IO4, 5 IO13, 6 IN1, 7 IO39, 8 GND. IN1: 5-V-tauglicher Eingang über Gatter 2 des 74HC4049 (invertierend, 10 kΩ Pull-up R8 nach 3V3), am D1 mini32 IO34; IO39 direkt auf den ADC (0–3,3 V, ungeschützt); IO4/IO13 direkt, 3,3 V.
- Kein Busabschluss und keine I²C-Pull-ups (das Display hat eigene). Unbenutzte Eingänge des U2 liegen an GND.
- Platine 80 × 95 mm, nur THT (RJ10 seitlich, Kabel nach unten; Display hochkant hinter der Platine, Bauteile nach hinten).
- Footprint-Maße gemessen: `docs/de/bauteilmasse.md`; Datenblätter: Herstellerdatenblatt.
