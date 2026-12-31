# Bauanleitung: Platine, Gehäuse, Firmware

Reihenfolge: ① Sicherheit lesen → ② Platine bestellen → ③ Bauteile besorgen → ④ bestücken und testen → ⑤ Gehäuse drucken → ⑥ Firmware bauen und flashen → ⑦ anschließen → ⑧ konfigurieren. Du arbeitest nur am Kleinspannungs-Bus des Bedienteils (ca. 13 V) und an einem 5-V-Netzteil. **Lies vorher [SAFETY.md](../../SAFETY.md).** Das Projekt ist ungetestet an anderen Geräten als einem Harvia Combi mit Griffin-Bedienteil.

## 1. Voraussetzungen prüfen
- Das SmartSauna-Bedienteil ersetzt das Griffin direkt: gleiche Maße für Wandmontage und Kabeldurchführung, derselbe RJ10-Stecker zur Leistungseinheit; zusätzlich braucht es 5 V.
- Ofen mit Griffin-Bedienteil, das über ein 4-adriges Kabel (RJ10-Modularstecker) an der Leistungseinheit hängt. Bus: GND, +13 V, RS-485 A/B. Die +13 V der Leistungseinheit nutzt die Platine **nicht**: Sie sind nur für das Bedienteil gedacht und belastbar nur mit etwa 1,4 W (das Griffin nimmt ca. 12 mA; unter Last bricht die Spannung schnell ein). ESP32 mit WLAN und Display brauchen deutlich mehr und haben kurze Stromspitzen. Deshalb bekommt die Platine eine eigene 5-V-Versorgung (Abschnitt 3); Braun (+13 V) bleibt am RJ10 unbeschaltet.
- Du kannst das Bedienteil abziehen (Hauptschalter aus). Mit angestecktem Bedienteil darf **kein** zweiter Sender am Bus hängen: die Firmware beendet dann sofort den Schreibmodus.
- Löten (THT), Multimeter, 3D-Drucker (oder Druckdienst), PlatformIO.

## 2. Platine bestellen
Platine 80 × 95 mm, 2 Lagen FR4, 1,6 mm, 35 µm Kupfer. Quelle: `hardware/schaltplan/pcb/`.
- **AISLER:** Die Datei `sauna.kicad_pcb` direkt im AISLER-Dienst hochladen (Beautiful Boards, nur Leiterplatte). **Empfohlen: ENIG** (Oberfläche Chemisch Nickel/Gold): das Display wird über die Pogo-Pads J4 angeschlossen. Die Federkontakte brauchen die ebene ENIG-Oberfläche; HASL ist dafür zu uneben.
- **Andere Hersteller (JLCPCB, PCBWay, …):** `hardware/schaltplan/pcb/sauna-gerber.zip` hochladen. Die Platine hält diese Regeln ein: min. Leiterbahn 0,2 mm, Abstand 0,2 mm, Via 0,8/0,4 mm (Übersicht: `docs/de/fertigerregeln.md`). Auslieferung ohne Bestückung.
- Platinenrevision: **v0.6** (Siebdruck „SAUNA-STEUERUNG v0.6 …“). **v0.6 ist nicht getestet** (vom Autor weder gefertigt noch bestückt); getestet ist v0.5 (gleiches Kupfer: v0.5.1 aus [Release 0.9.1](https://github.com/stefan-3r/SmartSauna/releases/tag/v0.9.1)). Die Haptik ist getestet, aber an v0.5. Unterschiede und Teststand: `docs/de/platine.md`, Abschnitt Revisionen. Diese Anleitung beschreibt v0.6.
- **Platine ändern (optional):** Veröffentlicht sind die fertigen Dateien (`sauna.kicad_pcb`, Gerber, Bestückungsdaten). Änderungen am Layout machst du direkt in KiCad 9; der Generator, mit dem die Platine entstanden ist, gehört nicht zum Repo.

## 3. Bauteile
Vollständige Liste mit Footprints: `hardware/schaltplan/bom.csv` (Datenblätter jeweils beim Hersteller laden). Wesentliche Teile:

| Ref | Teil | Hinweis |
|---|---|---|
| U3 | WEMOS **D1 mini32** (ESP32) | ohne Sockel direkt eingelötet; mit Buchsenleiste würde die Platine im Gehäuse um mindestens 3 mm höher bauen, siehe `docs/de/gehaeuse.md` (Abschnitt „ESP32 mit Buchsenleiste“, Parameter `wall_z`/`eye_h`) |
| U1 | **SN75176BP** DIP-8 + Fassung GS8 | RS-485-Transceiver |
| U2 | **74HC4049** DIP-16 + Fassung GS16 | invertierender Pegelwandler (3,3 V) |
| J1 | RJ10/4P4C-Buchse seitlich, Encitech RJJU-44-143-E7V-011 | Bus; Belegung GND, B, A, +13 V (+13 V unbeschaltet) |
| J3 | Schraubklemme 2-polig RM 5,0 | 5-V-Eingang (Pin 1 = +5 V, Pin 2 = GND) |
| F1 | PTC RLD60P135XF (1,35 A hold), **liegend** | siehe Bestückung |
| D1 | TVS P6KE6.8A | 5-V-Schiene |
| D2 | Schottky 1N5819 | Verpolschutz |
| D3, D4 | TVS **P6KE8.2CA** (bidirektional) | Bus A/B |
| R1 100 k, R2 10 k, R8 10 k, R3/R4 22 Ω | Metallschicht 0207 | R7 (2 k) bleibt leer: Er gehört zu einem Notaufbau **ohne** den Pegelwandler U2 (dann sitzt statt U2 ein 1-kΩ-Widerstand Ra und R7 bildet mit ihm einen Spannungsteiler für GPIO16). Mit U2 wird R7 nicht bestückt. Der Teiler invertiert nicht (Firmware dann mit `-DBUS_HW_RX_INVERT=0`); er ist nur ein Fallback und nicht empfohlen. |
| C1 470 µF/16 V, C6 10 µF, C8 220 µF/10 V | Elkos radial | Maße in `bom.csv` |
| C4, C5, C7 | 100 nF Keramik RM 5 | |
| JP1 (1×2) | Stiftleiste mit Jumper | trennt die 5 V vom D1 mini32 beim USB-Flashen (Jumper stecken = Platinenversorgung am ESP, abziehen = nur USB) |
| J6 (1×4, gewinkelt) | Stiftleiste 3V3, GND, SCL, SDA | **optional**, für die Haptik (`docs/de/hardware.md`) |
| – | **Haptik-Treiber:** DRV2605L-Modul (getestet: [Fafeicy, 2 Stück](https://www.amazon.de/dp/B0DMKTX6PT)) | **optional**, mit geschäumtem Doppelklebeband auf die Displayplatine |
| – | **Haptik-Motor:** flacher Münz-Vibrationsmotor 1027, 10 × 2,7 mm, DC 3 V, 80 mA (getestet: [GERUI, 10 Stück](https://www.amazon.de/dp/B0F42P63PW)) | **optional**, mit seiner eigenen Klebefolie |
| J5 (1×8) | Reserve-Stiftleiste | **optional**, nur bestücken, wenn du sie brauchst: Erweiterungen (IO4, IO13 mit 3,3 V; IO39 analog; IO19; 3V3/5V/GND) und der Anschluss eines **Reed-Türkontakts** (IN1, 5-V-tauglicher Eingang). Sonst bleibt sie leer |
| TP2–TP7 | Testpunkte | Messpunkte (5 V, GND, Bus A/B, 3V3, DE/RE) |
| – | **Display** Waveshare 3,5″ RPi LCD (F), SKU 30896 (ST7796S + GT911), [Produktseite](https://www.waveshare.com/wiki/3.5inch_RPi_LCD_(F)) | per Pogo-Pads J4; Befestigungsschrauben M2,5 liegen bei |
| – | **5-V-Netzteil**, z. B. Hutschienen-Netzteil HDR-15-5 (5 V, 2,4 A), Kabel 2 × 0,75 mm² | Jedes 5-V-Netzteil geht, wenn die Ausgangsspannung auf **5,1–5,2 V einstellbar** ist (D2 und das 75176 brauchen Reserve) und es **mindestens 1,5 A (ca. 8 W)** liefert; der PTC F1 begrenzt die Platine auf etwa 1,1–1,35 A. Die Werte sind Empfehlungen, kein Messprotokoll. |

Passprobe vor dem Löten: RJ10, Elkos, J3 und Display lose auflegen.

## 4. Bestücken und Testen
Vorbereitung: Lupe, Multimeter, Entlötlitze, Isopropanol. Reihenfolge flach → hoch:
1. Widerstände R1, R2, R3, R4, R8.
2. Dioden D2, D1, D3, D4. **Polung prüfen, bevor du lötest.** Der Ring markiert die Katode. D2: Anode zu J3, Ring zu F1. D1: **Ring zu +5 V**. D3/D4 sind ungepolt. Diodentest vorher: nur eine Richtung leitet (D1/D2). Falsch herum: D2 sperrt, D1 leitet im Betrieb und löst F1 aus.
3. Keramik-Kondensatoren C4, C5, C7.
4. IC-Fassungen U1 (GS8), U2 (GS16): zuerst eine Ecke löten, plan drücken, Rest löten. **ICs noch nicht einsetzen.**
5. PTC F1 liegend: Beine 3 mm hinter dem Körper um 90° abwinkeln, kurz und heiß löten (2–3 s je Bein), ggf. Wärmesenke.
6. Elkos C6, C8, C1 (langes Bein = Plus an Pad 1; Minus-Streifen auf die andere Seite).
7. Stiftleisten JP1, J5 und J6 nur falls genutzt; Testpunkte TP2–TP7. **Hinweis:** Die gewinkelten Stiftleisten J5 und J6 (nur falls bestückt) kommen auf die **Lötseite** (Rückseite, Seite des Displays): Du setzt sie von dort ein, verlötest sie auf der Vorderseite, die langen Stifte liegen in der Platinenebene: bei J5 nach innen, bei J6 zur (von der Bestückungsseite gesehen) rechten Platinenkante. Pin 1 ist das quadratische Pad. J5 kann auch auf der Bestückungsseite sitzen. Zwischen Platine und Display sind 8 mm Luft (Standoffs), ein Dupont-Stecker passt dort; auf v0.6 noch nicht am Gerät erprobt.
8. J3 und J1.
9. **Spannungstest ohne ICs und ohne ESP:** J3 (Pin 1 = +5 V). Zuerst Netzteil aus und 5 V ↔ GND an TP2/TP3 auf Kurzschluss messen. Dann Netzteil ein und an TP2 **5,1–5,2 V** einstellen (erwartet: Eingangsspannung minus 0,3…0,45 V durch D2). Wird etwas warm oder riecht: sofort aus.
10. ICs einsetzen (Kerbe zu Pin 1), zuletzt U3 (D1 mini32).
USB-Flashen immer mit **JP1 offen** und Bus abgezogen.

Löttipps: 330–350 °C (bleifrei 350–370 °C), 2–3 s je Stelle, Flussmittelreste mit Isopropanol entfernen. Pogo-Pads J4 nicht berühren (Fett) und nicht verzinnen.

## 5. Gehäuse drucken
Dateien in `hardware/gehaeuse/`: `slicer/*.3mf` (druckfertige PrusaSlicer-Projekte für Front und Korpus), `step/*.step` (Konstruktionsdaten), Maße in `parameter.csv`.
- Material PETG (Außenwand bleibt etwa auf Raumtemperatur).
- Front mit Display, Platine und Pfosten wird als Einheit abgenommen; Korpus mit Rückwand, Dübelaugen und Kabeldurchführung. In der Kabinenwand liegen wie beim Griffin ein Kabelloch (ca. 13,5 × 12,5 mm) für Bus und 5-V-Kabel und zwei Dübel für die Wandschrauben.
- **Platine:** vier Schrauben **M4×6 bis M4×10** in M4-Vierkantmuttern (Löcher H1–H4).
- **Display:** die vier M2,5-Schrauben liegen dem Display bei (HD1–HD4).
- **Magnete:** **8 Stück** Ø 8 mm × 3 mm (vier in der Front, vier im Korpus).
- **Wandbefestigung:** wie beim Griffin: zwei Holzschrauben 4 mm in den vorhandenen Dübeln (Abstand 71 mm diagonal), die Kabeldurchführung sitzt an derselben Stelle wie beim Griffin. Maße: `parameter.csv`.
- Das 3D-Modell steht auch auf [Printables](https://www.printables.com/model/1968378-wall-case-for-a-harvia-sauna-control-esp32-35-touc).

## 6. Firmware bauen und flashen
1. PlatformIO installieren (`pip install platformio`), Repo klonen.
2. `cp firmware/include/secrets.example.h firmware/include/secrets.h`, WLAN-Zugang, `OTA_PASSWORD` und optional MQTT eintragen (die Datei wird nie committet).
3. `python3 -I firmware/scripts/fw.py test` (Host-Tests brauchen einen C++-Compiler).
4. `python3 -I firmware/scripts/fw.py build --env d1mini32_display` (Display + Web-UI). Ohne Display: Env `d1mini32`.
5. Erster Flash per USB: `python3 -I firmware/scripts/fw.py usb --env d1mini32_display` (Bus abgezogen, JP1 offen). Danach über WLAN: `fw.py ota --host <ip-oder-name> --env …`.
6. Die Standard-Firmware **empfängt nur** (Schreibmodus aus). Schreibmodus einschalten: `[write_mode]` in `firmware/platformio.ini`, dann [SAFETY.md](../../SAFETY.md) beachten.

## 7. Anschließen
1. Hauptschalter des Ofens aus. Bedienteil abziehen, Platine per RJ10-Kabel an die Leistungseinheit stecken. 5-V-Netzteil an J3 (Polung!).
2. Hauptschalter an, Display zeigt Ist-Werte. Im Empfangsmodus erscheint die Anlage als lesbar („Bus ok“). Erst wenn die Anzeige stimmt, den Schreibmodus erwägen.

## 8. Konfigurieren und Fehlersuche
- **Türsensor (Pflicht, wenn du Fernstart oder die Leerlauf-Abschaltung nutzt):**
  1. **Per MQTT** (`in/door`, getestet): Ein Türkontakt in deinem Smart-Home-System schreibt den Zustand (`closed`/`open`/`unknown`, alle 60 s und bei Änderung) an die Steuerung ([MQTT](mqtt.md)). Das ist der einzige Weg, der am echten Ofen getestet ist.
  2. **Reed-Kontakt direkt an einem Pin** (ungetestet): am Reserve-Anschluss J5 (IN1, IO4 oder IO13), eingeschaltet mit `-DDOOR_SENSOR_PIN=<GPIO>` unter `[sauna_options]` (Pegel und Pull-up: `firmware/include/config.h`).
  3. **Ohne Türsensor** (nicht empfohlen): Dann gibt es keine Türprüfung beim Fernstart und keine Leerlauf-Abschaltung („niemand hat die Tür geöffnet“).
- **Sprache:** unter `[sauna_options]` `lang = en` statt `de` (Display und Web-Seite). Weitere Sprachen: [firmware/lang/README.de.md](../../firmware/lang/README.de.md).
- **Band „Nächster“ aus:** Auf dem Startbildschirm trägt das zuletzt nicht gelaufene Programm (Heiß/Feucht) ein gelbes Band „Nächster“. Abschalten mit `-DNEXT_PROGRAM_HINT=0` unter `[sauna_options]`.
- **Ofen ohne Verdampfer:** in `firmware/platformio.ini` unter `[sauna_options]` `flags = -DHAS_STEAMER=0` eintragen. Dann gibt es ein Programm „Start“, keine Feuchte-Anzeige und keine Feuchte-Befehle (am Gerät nicht erprobt).
- **Ohne Lüfter:** `-DHAS_FAN=0`. Nach dem Ausschalten geht die Steuerung direkt auf „Aus“, ohne Lüften und Nachheizen (am Gerät nicht erprobt).
- **Saunalicht:** Die Leistungseinheit hat einen Lichtausgang; die Steuerung schaltet ihn über eine Lampe in der Statusleiste und automatisch mit dem Programm. Ohne Licht: `-DHAS_LIGHT=0`. Mehrere Optionen stehen in einer Zeile: `flags = -DHAS_FAN=0 -DHAS_LIGHT=0`. Geprüft ist nur der Befehl am Bus, nicht mit angeschlossener Lampe.
- **Haptik:** `-DHAS_HAPTIC=1` für eine Vibration beim Bedienen am Display (DRV2605L und Münzmotor, Anschluss: [hardware.md](hardware.md)). Standard ist aus.
- Web-UI: `http://<gerätename>/`; MQTT: [mqtt.md](mqtt.md) (mit Hinweisen und Skript für ioBroker); Optionen (Reed-Türkontakt, NTP): `firmware/include/config.h`.
- Hilfe zur Fehlersuche (Bus-Logs): `tools/wlanlog.py` (Log per WLAN mitschreiben, nur mit den DevTools-Envs, z. B. `d1mini32_display_dev`), Protokollbeschreibung in `docs/de/protokoll.md`.
