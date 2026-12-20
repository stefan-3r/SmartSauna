# Platine: Schaltung und Bauteile

Schaltung und Bauteilentscheidungen der Platine. Bestückung: `docs/de/platine-bestueckung.md`; Maße: `docs/de/bauteilmasse.md`; Fertigerregeln: `docs/de/fertigerregeln.md`; Stückliste: `hardware/schaltplan/bom.csv`. Bestellt wurde bei AISLER („Beautiful Boards“, nur Leiterplatte, 1,6 mm, 35 µm, ENIG).

## Schaltung

```mermaid
flowchart LR
  subgraph Versorgung
    NT["5-V-Netzteil<br/>(auf 5,1–5,2 V)"] --> J3["J3<br/>Schraubklemme"]
    J3 --> D2["D2 1N5819<br/>Verpolschutz"]
    D2 --> F1["F1 PTC<br/>1,35 A"]
    F1 --> V5(["5-V-Schiene<br/>C1 470 µF, C4"])
    D1["D1 TVS 6,8 V"] -.- V5
  end
  subgraph Bus["RS-485-Bus"]
    J1["J1 RJ10<br/>A, B, GND<br/>(+13 V unbeschaltet)"] --- R["R3/R4: je 22 Ω<br/>D3/D4: TVS 8,2 V"]
    R --- U1["U1 SN75176BP<br/>RS-485-Transceiver"]
  end
  V5 --> U1
  V5 --> ESP["U3 D1 mini32<br/>(5V-Pin)"]
  V5 --> DISP["Display<br/>(J4 Pogo-Pads oder J2)"]
  U1 -- "RO" --> U2["U2 74HC4049<br/>Pegelwandler<br/>(invertierend, 3,3 V)"]
  U2 -- "GPIO16 (RX)" --> ESP
  ESP -- "GPIO17 (TX) → DI" --> U1
  ESP -- "GPIO26 → DE und /RE<br/>(100 kΩ nach GND)" --> U1
  ESP --- J5["J5 Reserve<br/>IO4, IO13, IN1, IO39,<br/>3V3, 5V, GND"]
```

- **Versorgung:** 5 V vom Hutschienennetzteil HDR-15-5 (2,4 A, galvanisch getrennt), Kabel 2 × 0,75 mm² (Silikonlitze, 50–60 cm, Aderendhülsen). Grund (Messung M1, Multimeter): Der Bus liefert nicht genug. Das Griffin nimmt ca. 12 mA bei 12,5 V; Lasten +13 V–GND: 470 Ω 11,72 V, 220 Ω 11,09 V, 100 Ω 9,7 V; Näherung V ≈ 12,86 V − 29 Ω · I, maximal ca. 1,4 W entnehmbar. Die +13 V des Busses bleiben unbeschaltet. Netzteil am Board auf **5,1–5,2 V** einstellen (Poti, an TP2 unter Last messen), weil D2 0,3–0,45 V kostet und der 75176 ≥ 4,75 V will. Test: 75176 lief bei 4,74 V stabil.
- **D2**: Verpolschutz direkt hinter J3. Ohne D2 klemmt D1 bei Verpolung nur auf ca. −1 V, das Netzteil geht in Hiccup, F1 löst evtl. nie aus. Fallback: Drahtbrücke statt Diode.
- **F1** = PTC RLD60P135XF (1,35 A halten, 2,7 A Auslösung; Ihold 1,09 A bei 40 °C, 0,85 A bei 60 °C), liegend montiert (Körper 14,5 × 19,6 × max. 3,1 mm, Beine 3 mm hinter dem Körper abwinkeln, Bohrung 1,1 mm). Reserve RLD60P110XF.
- **D1** = P6KE6.8A (Standoff 5,8 V, Klemmung 10,5 V) hinter F1: Spitzen und Verpolung auf dem Kabel. **D3/D4** = P6KE8.2CA bidirektional an A/B (Standoff 7,02 V, Klemmung ca. 11,3 V gegen 15 V Abs-Max des 75176); Leckstrom und Kapazität bei 128 µs/Bit unkritisch.
- **J3** = Schraubklemme 2-polig RM 5,0 (Körper 10,0 × 7,6 × 10,1 mm, Bohrung 1,3 mm, Kabel von oben).
- **Kein Abschluss** (RT/JP2 entfallen v0.5: kurze Leitung, 7,8 kBaud, der Griffin terminiert nicht, 120 Ω würde den Bias der LE wegziehen), **keine I²C-Pull-ups** (R5/R6 entfallen, das Display hat eigene). /RE hängt an DE (kein Echo).
- **U1/U2 stecken in Fassungen**. Abblock-C dicht an den ICs (C5 3,9–4,7 mm an U1, C7 3,1 mm an U2).
- **USB/JP1:** Beim USB-Flashen JP1 offen und Bus abgezogen (Masse über den PC).

## Pegelwandler U2 (74HC4049)
Gewählt statt 4050: DIP-16 bei Reichelt verfügbar, invertierend (Firmware `BUS_HW_RX_INVERT=1`, Standard). Marge (Datenblätter): RO High ≥ 2,7 V (400 µA) gegen VIH ca. 2,3 V bei 3,3 V (0,7 · VCC), RO Low ≤ 0,45 V gegen VIL ca. 1,0 V; Eingang bis 15 V zulässig, Ausgang 3,3 V (ESP-Abs-Max 3,6 V); Laufzeit ca. 20 ns gegen 128 µs/Bit. Unbenutzte Eingänge (U2 Pin 7, 9, 11, 14) an GND, Gatter 2 für IN1.

**Fallback ohne Pegelwandler** (nicht empfohlen, `R7`): U2 und R2 weglassen, **Ra 1 kΩ** stehend zwischen U2 Pin 3 (RS_RO) und Pin 2 (RS_RX), **R7 = Rb 2 kΩ** (RS_RX → GND, DNP-Footprint links von U2) bestücken. Pegel an GPIO16 ca. 3,16 V bei 4,74 V am 75176 (3,47 V bei 5,2 V; ESP-Grenze 3,6 V: 75176 nicht über ca. 5,1 V versorgen). Der Teiler invertiert nicht: Firmware mit `-DBUS_HW_RX_INVERT=0` bauen. Ohne R2 liegt GPIO16 im Sendebetrieb auf Low; Wirkung auf den RX-Puffer beim Umschalten ist Hypothese.

## Reserve-Leiste J5 (1×8, nur Löcher)
Bestückung nur bei Bedarf: gewinkelte Leiste auf der **Lötseite** (Stifte nach innen; zwischen Platine und Display sind 8 mm Luft) oder Drähte. Auf der Bestückungsseite stehen D2, D4, R3 und R4 im Weg, eine gerade Leiste mit Dupont-Steckern wäre höher als der RJ10. IO4/IO13: direkt, 3,3 V, bidirektional. **IN1:** 5-V-tauglich (bis 13 V) über Gatter 2 des U2 (J5.6 → U2 Pin 5, Pin 4 → IO34), **R8 10 kΩ** Pull-up nach 3V3 (Reedkontakt gegen GND geht direkt); das Gatter invertiert; die Firmware liest einen Reed-Türkontakt an IN1 mit `-DDOOR_SENSOR_PIN=34` (ungetestet, `docs/de/mqtt.md`). IO39 ist in der Firmware nicht belegt. **IO39:** direkt als Analogeingang (ADC1), 0–3,3 V, ungeschützt. IO0/2/12/15 (Strapping), IO35, IO36 bleiben unbenutzt.

## Display-Anschluss
J2 (1×13, gewinkelt auf der Lötseite, GH1.25-Kabel) in der Reihenfolge des Moduls (Pin 1 = TP_RST … 13 = VCC, Tabelle in `docs/de/hardware.md`) und **J4**: 12 runde Pogo-Pads (1,8 mm, Raster 2,54 mm) auf der Lötseite, Lage = Pi-40-Pin-Header-Raster, kontaktieren die Federstifte des Displays; **nur eine der beiden Verbindungen benutzen** (gleiche Netze). **MISO hat kein Pad** (Waveshare führt ihn nicht heraus; die Firmware schreibt nur, IO19 bleibt offen). **ENIG zwingend** (HASL zu uneben für Federkontakte). Sperrzone x 12,2–18,8, y 54,2–83,7 mm. Passprobe mit dem echten Display bleibt.
