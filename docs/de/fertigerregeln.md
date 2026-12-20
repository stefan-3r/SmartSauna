# Fertigerregeln PCBWay und AISLER

Zweiseitige FR4-Platine 1,6 mm, THT. Werte in mm, jeweils wörtlich von den Seiten übernommen (Umrechnung mil → mm nachgerechnet). Spalte "Projekt" = strengster Wert, nach dem wir auslegen und das KiCad-DRC einstellen.

Quellen: PCBWay <https://www.pcbway.com/capabilities.html> und <https://www.pcbway.com/pcb_prototype/PCB_Manufacturing_tolerances.html>; AISLER <https://community.aisler.net/t/pcb-design-rules/41>, <https://community.aisler.net/t/2-layer-1-6-mm-35-m-hasl-design-rules/3735> (35 µm HASL), `…/5464` (70 µm HASL), `…/3732` (35 µm ENIG), `…/5465` (70 µm ENIG).

| Parameter | PCBWay | AISLER 35 µm HASL | AISLER 35 µm ENIG | **Projekt** | Platine |
|---|---|---|---|---|---|
| Leiterbahnbreite min | 0,10 (empfohlen ≥ 0,15) | 0,20 | 0,125 | **0,20** | 0,30 / 0,60 |
| Abstand Kupfer–Kupfer min | 0,10; Tabelle "Tolerances": Pad–Spur 0,12, Pad/Spur–Fläche 0,20 | 0,15 | 0,125 | **0,20** | ≥ 0,20 (Router) |
| Via-Bohrung | 0,15–6,0 (Aufpreis < 0,2 bzw. < 0,3: Seiten widersprechen sich) | 0,30–0,45 | 0,25–0,45 | **0,30–0,45** | 0,40 |
| Via-Restring min | 0,15 | 0,20 (absolut 0,175) | 0,10 | **0,20** | 0,20 (Via 0,8/0,4) |
| Bauteilloch (PTH) Bohrung | 0,15–6,0 | 0,5–5,6 | 0,5–5,6 | **0,5–5,6** | 0,8–1,3 |
| PTH-Restring min | 0,15 (Standard); 0,254 (Tabelle "Advanced", Bauteilloch); 0,20 (Tolerances) | 0,30 | 0,30 | **0,30** | ≥ 0,35 |
| NPTH Bohrung | wie oben | 0,5–5,6 | 0,5–5,6 | **0,5–5,6** (größere Löcher als Ausschnitt auf Edge.Cuts, z. B. Fingerloch 8 mm) | 3,2 (M3, Zapfen) |
| Bohrung zu Bohrung min | 0,406 Bauteilloch (Advanced) | 0,30 | 0,30 | **0,40** | ≥ 1,2 |
| NPTH zu Kupfer | 0,20 (min 0,15) | 0,25 | 0,25 | **0,25** | ≥ 1,2 |
| Kupfer zum Rand | 0,30 (min 0,25) | 0,30 | 0,30 | **0,30** (KiCad 0,5) | ≥ 0,88 |
| Lötstopp-Steg | 0,10 (grün) | 0,10 (HASL: Pflicht) | 0,10 | 0,10 | KiCad-Standard |
| Silkscreen Linie / Texthöhe | 0,15 / 0,8 | 0,15 / 0,8 | 0,15 / 0,8 | **0,15 / 0,8** | 0,15 / 0,8 |
| Silkscreen zu Pad | **nicht angegeben** | 0,125; Druck auf Pads nicht unterstützt | 0,125 | 0,125 (KiCad `min_silk_clearance`) | DRC 0 Verstöße |
| Platinenmaß | min 3 × 3 bis max 600 × 1200 (Seiten widersprechen sich) | 10 bis 500 | 10 bis 500 | 10–500 | 100 × 90 |

## Hinweise zur Bestellung
- **Oberfläche ENIG** (nicht HASL), weil die Pogo-Pads J4 für die Federstifte des Displays plan und oxidationsfrei sein müssen (`docs/de/platine.md`, Display-Anschluss). Gilt für die ganze Platine, nicht pro Seite. „Projekt“ ist der strengste Wert und gilt für beide Fertiger.
- **25 % Rabatt durch Logo-Platzhalter:** vier einzelne Silkscreen-Linien 0,08382 mm (3,3 mil), Seitenverhältnis 4:1, lange Seite 30–60 mm; AISLER ersetzt sie durch das Logo. Das Logo-Feld sitzt auf der Lötseite unter dem D1 mini32 (36 × 9 mm bei x 29,5 / y 59,5), ohne Vias darunter.

## Dateivorgaben
- **AISLER:** keine Angaben zu Dateinamen oder ZIP-Aufbau auf den Regelseiten; die Vorschau (Plattform) erkennt die KiCad-Ausgabe. Design-Rule-Dateien: <https://github.com/AislerHQ/aisler-support> (nicht gelesen).
- **PCBWay:** "gerber file,.pcb,.pcbdoc or.cam file format"; Dateinamen, Endungen, Unterordner und getrennte PTH/NPTH-Bohrdatei sind nicht beschrieben. Seite verweist auf den Online-Gerber-Viewer (<https://www.pcbway.com/project/OnlineGerberViewer.html>, nicht gelesen).
- **Gerber-ZIP:** Die ZIP muss die Dateien direkt in der Wurzel enthalten (kein Ordner). Die Datei `hardware/schaltplan/pcb/sauna-gerber.zip` mit 9 Dateien **direkt in der Wurzel**: sieben Ebenen (`.gtl.gbl.gts.gbs.gto.gbo.gm1`) und getrennt `sauna-PTH.drl` / `sauna-NPTH.drl`. Ohne Paste-, Fab-, Courtyard-, User-Ebenen und ohne `.gbrjob`.

## Abweichungen der Fertigerangaben
- PCBWay: Plattengröße, Dickenbereich, Bohrungsgrenzen (0,15 vs. 0,2 mm) und NPTH-Toleranz (±0,05 vs. ≥ ±0,075) unterscheiden sich zwischen den beiden Seiten; für den Bauteilloch-Restring nennt die "Advanced"-Tabelle 0,254 statt 0,15. Wir nutzen den strengeren Wert (0,30 über AISLER), vor Bestellung beim Fertiger bestätigen.
- AISLER-Seiten sind pro Variante (Kupferdicke, Oberfläche) getrennt; unsere Spalte nimmt 35 µm HASL (strengste). Die Seite "2-layer-hd-design-rules/3732" enthält tatsächlich die ENIG-Werte, keine HD-Variante.
- Lötstopp-Öffnung (Freistellung um das Pad) steht bei AISLER nicht als Zahl; bei PCBWay nur in der "Advanced"-Tabelle (≥ 0,051).
- Beide Fertiger haben eigene DFM-Prüfungen beim Hochladen: die endgültige Freigabe bleibt deren Prüfung (Vorschau bei AISLER, Bestellprüfung bei PCBWay).

## AISLER-Tests vor der Bestellung (<https://community.aisler.net/t/smart-tests/52>)
- Vor der Bestellung läuft nur der **Vergleich Netzliste ↔ Layout** (aus der hochgeladenen CAD-Datei, IPC-D-356 wird automatisch extrahiert): Warnung "Unconnected Pads" (Pads eines Netzes nicht verbunden) und "Shortened Pads" (verschiedene Netze verbunden), sichtbar als "Processing Notes" im Board Viewer; man kann bewusst trotzdem bestellen.
- Der eigentliche **E-Test (OPEN/SHORT, Widerstandsmessung)** läuft erst nach der Fertigung am Panel; Ergebnis im Projekt-Tab "Tests" je Revision. Schwellwerte nicht angegeben.
- Keine DRC-Prüfung, keine Bauteil-/Footprint-/Stücklistenprüfung. Design-Regeln: <https://aisler.net/help/design-rules-and-specifications/design-rules> (nicht gelesen).
