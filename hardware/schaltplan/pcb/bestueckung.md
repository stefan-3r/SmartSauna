# Bestueckungsplan

Koordinaten in mm ab linker oberer Platinenecke, Bauteil-Ursprung (bei DIP Pin 1). Alle Bauteile auf der Oberseite.

Reihenfolge: 1. flache Teile (Widerstaende, Dioden, Scheibenkondensatoren, Testpunkte) 2. Stiftleisten und Jumper 3. Elkos 4. DIP-Chips, Module, Buchse, D1 mini zuletzt.
Annahmen/Platzhalter: J2-Reihenfolge, Display noch nicht vermessen.

| Ref | Wert | Footprint | x | y | Drehung | Hinweis |
|---|---|---|---|---|---|---|
| F1 | Polytronics RLD60P135XF (Reichelt RLD60P135XF), Ihold 1,35 A / Itrip 2,7 A / 60 V, radial RM 5,1, LIEGEND montiert | (im Generator) | 22.5 | 12 | 90 | PTC RLD60P135XF (1,35 A halten) LIEGEND: Beine 3 mm hinter dem Körper um 90 Grad abwinkeln, Körper (14,5 x 19,6 x max 3,1 mm) liegt flach auf der Bauteilseite, ungepolt |
| D1 | P6KE6.8A (TVS 5-V-Eingang, DO-15, Standoff 5,8 V) | Diode_THT:D_DO-15_P10.16mm_Horizontal | 22 | 21 | 0 | TVS P6KE6.8A: Kathode (Ring) zu 5 V (hinter F1), Anode zu GND |
| D2 | 1N5819 (Verpolschutz in Reihe hinter J3, DO-41; Bruecke statt Diode moeglich) | Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal | 11 | 28 | 90 |  |
| C1 | 470 uF/16 V (5-V-Eingang, WLAN-Spitzen) | Capacitor_THT:CP_Radial_D8.0mm_P3.50mm | 49 | 9 | 0 | Elko 470 uF/16 V stehend, gepolt: Plus (Pad 1, langes Bein) zu 5 V |
| C4 | 100 nF | Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm | 70.4 | 14.5 | 90 | Scheibenkondensator 100 nF, ungepolt |
| J3 | 5-V-Eingang, Schraubklemme 2-polig RM 5,0 (gemessen), Pin 1 = +5 V, Pin 2 = GND | (im Generator) | 11 | 11 | 0 | 5-V-Eingang: Schraubklemme 2-polig RM 5,0 (gemessen), Pin 1 = +5 V (Hutschienennetzteil HDR-15-5, Poti am Netzteil so, dass am Board 5,1-5,2 V ankommen), Pin 2 = GND; Lochbild Platzhalter, Teil messen |
| JP1 | Jumper 5V-Trennung (ESP) | Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical | 56.5 | 37.5 | 0 | Jumper: bei USB am D1 mini OFFEN lassen, Bus abziehen |
| TP2 | TP 5 V | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 5.5 | 11.5 | 0 | Testpunkt 5 V |
| TP3 | TP GND | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 5.5 | 15.5 | 0 | Testpunkt GND |
| J1 | RJ10/4P4C seitlich, Encitech RJJU-44-143-E7V-011 (Conrad 1897252) | (im Generator) | 23.5 | 67.5 | 0 | RJ10/4P4C seitlich (Encitech RJJU-44-143-E7V-011), Oeffnung/Kabel nach unten, Vorderkante 10,65 mm vor dem Platinenrand; Lochbild nach Datenblatt; Belegung 1 GND, 2 B, 3 A, 4 (+12 V) unbeschaltet |
| D3 | P6KE8.2CA (TVS bidirektional, A gegen GND) | Diode_THT:D_DO-15_P10.16mm_Horizontal | 5.3 | 56.8 | 270 | TVS P6KE8.2CA bidirektional, ungepolt: A gegen GND |
| D4 | P6KE8.2CA (TVS bidirektional, B gegen GND) | Diode_THT:D_DO-15_P10.16mm_Horizontal | 30.9 | 34.2 | 180 | TVS P6KE8.2CA bidirektional, ungepolt: B gegen GND |
| R3 | 22 | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 21 | 50 | 180 |  |
| R4 | 22 | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 15.4 | 44.8 | 0 |  |
| U1 | SN75176BP DIP-8 | Package_DIP:DIP-8_W7.62mm | 38.5 | 49.5 | 180 | SN75176BP, DIP-8 einloeten: Kerbe/Pin 1 nach unten rechts (Platine um 180 Grad gedreht), vorher testen |
| R1 | 100k (DE Pull-down) | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 58.8 | 25.5 | 270 |  |
| C5 | 100 nF | Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm | 27 | 49.5 | 90 | Scheibenkondensator 100 nF, ungepolt, nah an U1 |
| C6 | 10 uF/16 V (Bestand 25 V, D4,2 x 8,2) | Capacitor_THT:CP_Radial_D5.0mm_P2.00mm | 26 | 41 | 90 | Elko stehend, gepolt: Plus (Pad 1) zu 5 V |
| U2 | 74HC4049 (DIP-16, INVERTIERENDER Pegelwandler RO, VCC 3V3) | Package_DIP:DIP-16_W7.62mm | 44 | 27.1 | 0 | 74HC4049 (invertierend), DIP-16 einloeten: Kerbe/Pin 1 oben links; unbenutzte Eingaenge sind in der Schaltung an GND gelegt. FALLBACK statt U2: Ra 1k stehend in die Loecher Pin 3 und Pin 2 (Beschriftung), R7 (Rb 2k) bestuecken, R2 weglassen, Firmware mit Build-Flag -DBUS_HW_RX_INVERT=0 bauen (Standard ist 1). Gatter 2 (Pin 5 Eingang IN1, Pin 4 Ausgang) ist der 5-V-taugliche Reserveeingang von J5 Pin 6 |
| R2 | 10k (Pull-up Wandlereingang) | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 34 | 88 | 0 |  |
| C7 | 100 nF (U2) | Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm | 44 | 24 | 90 | Scheibenkondensator 100 nF, ungepolt, nah an U2 |
| R7 | 2k (DNP, Fallback-Teiler Rb) | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 38.5 | 21.0 | 270 | Rb 2k, nur im Fallback ohne U2 (Spannungsteiler RO -> GPIO16): bestuecken, sonst leer |
| R8 | 10k (Pull-up IN1) | Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal | 40.2 | 38.5 | 90 | 10k Pull-up IN1 nach 3V3 (offener Eingang schwebt nicht, Reedkontakt gegen GND geht direkt) |
| U3 | D1 mini32 (eingeloetet) | (im Generator) | 38.8 | 53 | 0 | D1 mini32: auf alle 40 Loecher Stifte (Innenreihen 1x8+, Aussenreihen), USB rechts, Antenne links, Bereich darunter kupferfrei |
| J2 | Displayanschluss Stiftleiste 1x13 (2,54 mm), Reihenfolge wie am Display-Modul (Pin 1 = TP_RST, Pin 13 = VCC) | Connector_PinHeader_2.54mm:PinHeader_1x13_P2.54mm_Vertical | 73.78 | 49.7 | 270 | Stiftleiste 1x13 gewinkelt (Fallback: mitgeliefertes GH1.25-13-Pin-Kabel), Reihenfolge wie am Display-Modul: Pin 1 = TP_RST (rechts), Pin 13 = 5 V (links); Kabelfarben auf der Rueckseite; NICHT zusammen mit J4 benutzen |
| J4 | Display-Pogo-Pads (12 Kontaktflaechen auf der Loetseite, parallel zu J2; nur eine der beiden Verbindungen benutzen) | (im Generator) | 14.23 | 81.72 | 0 | Display-Pogo-Pads auf der LOETSEITE (B.Cu, nichts bestuecken, nur Pads): Display liegt auf den vier Standoffs, die Federstifte druecken auf diese Pads; ENIG-Oberflaeche noetig; Sperrzone um das Feld: keine Beinchen, Vias, Testpunkte; Lage aus Foto, ungemessen |
| J5 | Reserve-Stiftleiste 1x8 (nur Loecher): GND, 3V3, 5V, IO4, IO13, IN1 (5-V-Eingang ueber U2), IO39 (analog), GND | Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical | 4.5 | 30.4 | 0 | Reserve-Stiftleiste 1x8, nur Loecher: 1 GND, 2 3V3, 3 5V, 4 IO4, 5 IO13, 6 IN1 (5-V-Eingang ueber U2, Firmware liest invertiert), 7 IO39 (analog, 0-3,3 V, ohne Schutz), 8 GND. Bestueckung spaeter: gewinkelte Leiste nach innen oder Draehte (gerade Leiste mit Dupont-Steckern waere hoeher als der RJ10) |
| C8 | 220 uF/10 V (am D1 mini) | Capacitor_THT:CP_Radial_D5.0mm_P2.00mm | 51.9 | 21.6 | 90 | Elko stehend, gepolt: Plus (Pad 1) zu 5 V (D1-mini-Seite) |
| TP4 | TP Bus A | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 6.0 | 52.0 | 0 | Testpunkt Bus A |
| TP5 | TP Bus B | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 8.7 | 72.9 | 180 | Testpunkt Bus B |
| TP6 | TP 3V3 | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 46.5 | 88 | 180 | Testpunkt 3,3 V |
| TP7 | TP DE/RE | TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm | 63.9 | 25.6 | 180 | Testpunkt DE/RE |
| H1 | M4 | MountingHole:MountingHole_4.3mm_M4 | 4 | 4 | 0 | M4-Befestigung |
| H2 | M4 | MountingHole:MountingHole_4.3mm_M4 | 76 | 4 | 0 | M4-Befestigung |
| H3 | M4 | MountingHole:MountingHole_4.3mm_M4 | 4 | 91 | 0 | M4-Befestigung |
| H4 | M4 | MountingHole:MountingHole_4.3mm_M4 | 76 | 91 | 0 | M4-Befestigung |
| H5 | Fingerloch 8 mm | (im Generator) | 25.4 | 89.2 | 0 | Fingerloch 8 mm unter RJ10: Haltenase des Steckers hochbiegen |
| HD1 | M2.5 Display | MountingHole:MountingHole_2.7mm_M2.5 | 15.5 | 31.12 | 0 | M2.5-Schraube in Display-Standoff (8 mm hoch) |
| HD2 | M2.5 Display | MountingHole:MountingHole_2.7mm_M2.5 | 64.5 | 31.12 | 0 | M2.5-Schraube in Display-Standoff |
| HD3 | M2.5 Display | MountingHole:MountingHole_2.7mm_M2.5 | 15.5 | 89.12 | 0 | M2.5-Schraube in Display-Standoff |
| HD4 | M2.5 Display | MountingHole:MountingHole_2.7mm_M2.5 | 64.5 | 89.12 | 0 | M2.5-Schraube in Display-Standoff |
