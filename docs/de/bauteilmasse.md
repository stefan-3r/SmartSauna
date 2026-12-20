# Bauteilmaße (gemessen)

Gemessen mit dem Messschieber an den verwendeten Teilen. Rastermaß = Beinabstand außen-außen minus Beindicke (Mitte-Mitte). Bohrung nach KiCad-Footprint. Gehäuse-Parameter: `hardware/gehaeuse/parameter.csv`. Reichelt-Bezeichnungen aus `hardware/schaltplan/bom.csv` (dort nur als Name, nicht als Bestellnummer).

## Ergebnis Bohrungen
Alle Bohrungen sind groß genug (Spiel mindestens 0,24 mm, übliche Faustregel Bein + 0,3 bis 0,4 mm). Offen: 22 Ω, 10 kΩ, 100 kΩ (sehen wie der 2,2-kΩ-Widerstand aus, nicht einzeln gemessen).

| Ref | Bauteil (Reichelt) | Körper | Bein | Rastermaß | Footprint | Bohrung | Spiel |
|---|---|---|---|---|---|---|---|
| R1–R7, RT | Widerstand 0207 (`METALL 120`, 2,2 kΩ Vorrat) | Ø2,3 × 6,3 (RT: 6,7) | 0,4–0,5 | 7,62 | `R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm` | 0,8 | ≥ 0,3 |
| C4, C5, C7 | `KERKO 100N` | Scheibe Ø5,7 × 2,3 | 0,42 | 5,08 | `C_Disc_D5.0mm_W2.5mm_P5.00mm` | 0,8 | 0,38 |
| C1 | Haiku 470 µF/16 V | Becher Ø8,3 × 12,6 | 0,45 | 3,5 | `CP_Radial_D8.0mm_P3.50mm` | 0,8 | 0,35 |
| C6 | 10 µF/25 V (Bestand, statt 16 V) | Becher Ø4,2 × 8,2 | 0,4 | 1,4 | `CP_Radial_D5.0mm_P2.00mm` (unverändert; Beine auf 2,0 spreizen) | 0,8 | 0,4 |
| C8 | 220 µF/10 V (Bestand; 25-V-Typ wäre Ø4,2 × 8,1, RM 1,45) | Becher Ø5,2 × 11,6 | 0,5 | 1,8 | `CP_Radial_D5.0mm_P2.00mm` | 0,8 | 0,3 |
| (nicht verbaut) | 1000 µF/16 V | Becher Ø10,2 × 17,35 | 0,6 | 5,0 | `CP_Radial_D10.0mm_P5.00mm` | – | – |
| D1 | `P6KE 6,8A` (DO-15) | Ø3,4 × 6,3 | 0,72 | 10,16 | `D_DO-15_P10.16mm_Horizontal` | 1,2 | 0,48 |
| D3, D4 | `P6KE 8,2CA` (DO-15) | Ø3,4 × 6,3 | 0,72 | 10,16 | wie D1 | 1,2 | 0,48 |
| D2 | `1N 5819` (DO-41) | Ø2,6 × 5 | 0,6 | 10,16 | `D_DO-41_SOD81_P10.16mm_Horizontal` | 1,1 | 0,5 |
| J3 | Schraubklemme 2-polig | 10,0 breit × 7,6 tief × 10,1 hoch | 0,9 | 4,9 (Teil RM 5,0) | im Generator, jetzt RM 5,0 | 1,3 | 0,4 |
| F1 | `RLD60P135XF` | Scheibe Ø13,2 × 2,5, Länge mit Beinknick 18,8 | 0,8 | 5,2 | im Generator, RM 5,1 | 1,1 | 0,3 |
| (Reserve) | `RLD60P110XF` | Scheibe Ø11,6 × 2,5, 17,8 | 0,75 | 5,35 | – | 1,1 | 0,35 |
| (Reserve) | `RLD60P075XF` | Scheibe Ø9,3 × 2,2, 13,15 | 0,5 | 5,6 | – | 1,1 | 0,6 |
| J1 | RJ10 Encitech RJJU-44-143-E7V-011 | 20,5 tief, 11 breit, Kragen 13,6, 15,8 hoch; Pfosten Ø3,0, Abstand 7,65 | Fahne 0,35 dick, 0,5 breit | – | im Generator (Herstellerzeichnung) | Ø0,9 / Pfosten 3,2 | 0,4 / 0,2 |
| JP1, JP2, J2, U3 | Stiftleisten `ECON SL40G1` gerade, `SL 1X40W 2,54` gewinkelt | Kunststoff 2,5 hoch; Stift 0,64 quadratisch (Diagonale 0,9), lang 6, kurz 3 (gewinkelt: 3,8 bis zur Kante des geraden Stifts) | 0,64 | 2,54 | `PinHeader_…2.54mm`, U3 im Generator | 1,0 | 0,1 diagonal |
| U1, U2 | DIP-Fassung GS8 / GS16 | GS8 10,1 × 10,2, GS16 10,1 × 20,3, je 5 mm hoch; Fahne 0,18 | 0,18 | 2,54 / 7,62 | `DIP-8_W7.62mm`, `DIP-16_W7.62mm` | 0,8 | ≥ 0,3 |
| D1–D4, U1/U2 ohne Fassung | Dioden/ICs (Datenblatt) | DIP-16 Bein 0,5, DO-15 0,56–0,86, DO-41 0,71–0,864 | – | – | – | – | – |

## Anmerkungen
- **C1:** Footprint D8,0/RM 3,5 (470 µF); Körperhülle Ø8,6.
- **C6 25 V statt 16 V:** unkritisch, die Betriebsspannung ist 5 V.
- **C8 10 V:** 220 µF/10 V auf der 5-V-Schiene hat Faktor 2 Reserve, reicht. Der 25-V-Typ hat RM 1,5 (kleinere Pads nötig), deshalb nicht genommen.
- **Fassungen:** nur einlöten, wenn die Gesamthöhe nicht steigt. Höchstes Bauteil ist J1 mit 15,8 mm; DIP-16 mit Fassung (5 mm) plus IC (ca. 3,5 mm) bleibt unter 9 mm. Fassungen erhöhen die Gesamthöhe daher nicht. Körperhüllen in `bodies.py` (DIP-8 9,1, DIP-16 19,3 lang) decken die Fassungen ab.
- **F1:** Die Bauteilhöhe (liegend) steht mit 3,1 mm aus dem Datenblatt im Parameter `f1_h`; gemessen 2,5 mm Scheibendicke.
- **Scheibenkondensatoren:** Scheibe Ø5,7 ist breiter als die 5,0 mm im Footprint. Nur die Hülle zählt (bis ±2,7 mm), Pads und Bohrung stimmen.
- **Datenblatt-Quellen:** Diodes 1N5817–1N5819 (Beinmaß C 0,71–0,864), Littelfuse P6KE (C 0,56–0,86), ST M74HC4049 (b 0,5), Encitech 3257-0011 (Zeichnung Bohrbild Ø0,90).
