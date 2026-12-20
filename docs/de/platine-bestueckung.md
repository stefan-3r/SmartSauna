# Platine: Bestückung (Reihenfolge, Polung, Löttipps)

Grundlage: `hardware/schaltplan/bom.csv`, Hinweise am Teil im Siebdruck, Schaltung und Entscheidungen in `docs/de/platine.md`, Maße in `docs/de/bauteilmasse.md`. Danach Gesamttest M4 (`docs/de/platine.md`, offene Punkte).

## Vorbereitung
- Passprobe zuerst: RJ10 (J1), Elkos, J3, Display lose auflegen (`docs/de/platine.md`, offene Punkte 2).
- Lupe oder Handy-Makro, Multimeter (Durchgang, Widerstand, Diodentest), Entlötlitze, Isopropanol.
- U1/U2 kommen **in Fassungen** (GS8/GS16). Gesamthöhe bleibt unter 9 mm, höchstes Teil ist J1 mit 15,8 mm.

## Reihenfolge (flach nach hoch)
1. **Widerstände:** R1 100k, R2 10k, R3/R4 22 Ω, R8 10k. R7 (2k) bleibt leer (nur Fallback ohne U2). Vor dem Einbau gegen Farbcode/Messung prüfen.
2. **Dioden** D2, D1, D3, D4 (Polung siehe unten).
3. **Keramik-Cs:** C4, C5, C7 (100 nF, ungepolt). C5/C7 dicht an U1/U2.
4. **IC-Fassungen** U1 (GS8), U2 (GS16): erst eine Eckfassung löten, plan drücken, Rest löten. Kerbe der Fassung wie Siebdruck: U1 Pin 1 unten rechts (Platine um 180° gedreht), U2 Pin 1 oben links. **ICs noch nicht einsetzen.**
5. **PTC F1:** liegend (Kühlung siehe unten).
6. **Elkos:** C6 (10 µF), C8 (220 µF), C1 (470 µF). Plus (Pad 1, langes Bein) an 5 V; der Minus-Streifen am Becher gehört auf die andere Seite. C6/C8 haben RM 1,4/1,8 gegen Footprint 2,0, Beine leicht spreizen.
7. **Stiftleisten:** JP1 (gerade 1×2), J2 (gewinkelt 1×13) nur, wenn du das Display per Kabel statt über die Pogo-Pads anschließt, und J5 (gewinkelt 1×8) nur bei Bedarf. **Gewinkelte Leisten kommen auf die Lötseite** (von dort einsetzen, auf der Vorderseite verlöten, Stifte in der Platinenebene nach innen): Auf der Bestückungsseite ist für Dupont-Stecker kein Platz. J4 sind nur Pads.
8. **Testpunkte:** TP2–TP7.
9. **Hohe Teile:** J3 (Schraubklemme, Drahteinführung zur Platinenkante), J1 (RJ10, Pfosten mit Fahnen).
10. **Spannungstest ohne ICs und ohne ESP** (siehe unten), danach ICs in die Fassungen (Kerbe zu Pin 1).
11. **U3 (D1 mini32)** zuletzt und **ohne Sockel direkt eingelötet**: Eckige Stifte passen nicht in Rundloch-Buchsenleisten, und mit Buchsenleiste fehlten 2 mm am Schraubenauge der unteren Wandschraube. Beim Löten ESP aufsetzen, damit die Stifte parallel sitzen. Bei USB-Flashen JP1 offen und Bus abgezogen.

## Dioden: Einbaurichtung erkennen und messen
Bei bedrahteten Dioden markiert der **Ring (Balken) die Katode**. Strom fließt von Anode zu Katode.

| Ref | Teil | Lage auf der Platine | Messung vor dem Einbau (Diodentest) |
|---|---|---|---|
| D2 | 1N5819 Schottky | Anode zu J3 (V5_J), **Ring zu F1** (V5_IN) | Rot an Nicht-Ring, Schwarz an Ring: ca. 0,15–0,3 V. Umgekehrt: „OL“ |
| D1 | P6KE6.8A TVS (unidirektional) | **Ring zu 5 V** (hinter F1), Anode zu GND | Rot an Nicht-Ring, Schwarz an Ring: ca. 0,5–0,7 V. Umgekehrt: „OL“ (Durchbruch bei 6,8 V liegt über der Messspannung) |
| D3, D4 | P6KE8.2CA TVS bidirektional | ungepolt (A bzw. B gegen GND) | „OL“ in beide Richtungen; Ring (falls vorhanden) egal |

- Der Diodentest zeigt die Durchlassspannung; die Zahlen hängen vom Multimeter ab. Wichtig ist, dass nur eine Richtung leitet. Leitet bei D2/D1 keine Richtung oder beide, ist das Teil defekt oder vertauscht (D3/D4 sind kein Test, nur Sperre).
- Ring am Teil mit der Ringmarkierung im Siebdruck bzw. mit Foto abgleichen, bevor du lötest. Nach dem Löten die Ringe noch einmal gegen den Plan prüfen.
- Falsch herum eingebaut: D2 sperrt (keine 5 V), D1 leitet bei Normalbetrieb in Durchlassrichtung, belastet das Netzteil und löst F1 aus. Deshalb diese zwei besonders prüfen.
- Verpolung nicht „zum Test“ anlegen.

## PTC F1 kühlen
- Liegend montieren: Beine 3 mm hinter dem Körper um 90° abwinkeln, Bohrung 1,1 mm, Körper liegt flach (ca. 14,5 × 19,6 × 3,1 mm).
- Kurz und heiß löten (2–3 s je Bein, 330–350 °C), nicht lange warten. Der Kunststoffkörper verträgt keine lange Hitze, und ein lange erwärmter PTC kann seinen Kaltwiderstand verändern.
- Als Wärmesenke eine Krokodilklemme oder Flachzange zwischen Körper und Lötstelle auf das Bein klemmen und erst dann löten. Bein vor dem Löten nicht mit Zugspannung auf den Körper biegen.
- Danach Widerstand messen: Kaltwiderstand im Bereich weniger hundert mΩ, deutlich über 1 Ω wäre auffällig.

## Löttipps
- **Flussmittel:** nicht zwingend. Lot mit Flussmittelseele (Kolophonium) genügt für Durchsteckteile auf ENIG. Separates no-clean-Flussmittel (Stift/Gel) lohnt für Nacharbeit, Entlöten, bleifreies Lot oder oxidierte Beine.
- 330–350 °C bleihaltig, 350–370 °C bleifrei. Lieber kurz und heiß als lange und kühl (ENIG-Pads schonen).
- 2–3 s je Stelle: Pad und Bein gemeinsam erwärmen, Lot an die Verbindungsstelle geben, nicht an die Spitze.
- Masseflächen (GND, J3, RJ10-Pfosten) ziehen Wärme: breite Meißelspitze, etwas länger.
- Gute Stelle: glänzender kleiner Kegel. Matt und kugelig = Kaltlötstelle, mit etwas frischem Lot nachlöten.
- Teile mit Klebeband oder Knete fixieren, Platine umdrehen, löten; Beine direkt an der Lötstelle kürzen (keine Brücken).
- Flussmittelreste mit Isopropanol und Pinsel entfernen, besonders um U1/U2 (hochohmige Eingänge, R1 100k, R2 10k).

## Pogo-Pads J4 reinigen
- Nichts bestücken, Pads nicht mit Lot oder Fingern berühren (Fett erhöht den Kontaktwiderstand und fördert Oxidation).
- Fingerabdrücke: Isopropanol ≥ 90 %, fusselfreies Tuch oder Wattestäbchen, ohne Druck wischen, trocknen lassen. ENIG verträgt das.

## Spannungstest vor ICs und ESP
1. Netzteil aus, J3 anschließen (Pin 1 = +5 V, Pin 2 = GND), 5 V ↔ GND an TP2/TP3 ohne Spannung auf Kurzschluss prüfen (C1 lädt beim Messen kurz auf, danach hoher Widerstand).
2. Netzteil ein, am Poti **5,1–5,2 V** einstellen, an TP2 unter Last messen. Erwartung: Eingangsspannung − 0,3…0,45 V (D2).
3. Wird irgendetwas warm oder riecht, sofort aus.
4. Dann U1/U2 einsetzen, danach U3.
5. Anstecken an die laufende LE nur mit Hauptschalter aus oder ausdrücklicher Freigabe (`SAFETY.md`, Sicherheit).
