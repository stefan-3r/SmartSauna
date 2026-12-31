# UI: Bedienung, Zustände, Gestaltung

Gemeinsame Oberfläche für das Display (LVGL, `firmware/lib/sauna_lvgl`) und die Web-Seite (`firmware/platform/esp32/webui_sauna.h`, Route `/`). Logik und Zustände liegen in `firmware/lib/sauna_ui` und sind ohne Display testbar. Bilder: `docs/img/ui-display.de.png`. Die Texte beider Oberflächen kommen aus `firmware/lang/` (Sprache zur Bauzeit, Standard Deutsch; [Anleitung](../../firmware/lang/README.de.md)); unten stehen die deutschen.

## 1. Rahmen
- Display 3,5" IPS, 320 × 480, kapazitiver Touch, **Hochformat**. Das Gerät hängt außerhalb der Kabine im Trockenen.
- Alle Aktionen der Oberfläche sind auch per MQTT auslösbar; Zustände, Ist-Werte und Fehler werden veröffentlicht (`docs/de/mqtt.md`).
- Zwei Bauformen: mit Verdampfer (Programme **Heiß** und **Feucht**) und ohne (`-DHAS_STEAMER=0`: ein Programm **Start**, keine Feuchte, siehe Abschnitt 9).

## 2. Nutzung im Alltag
- Zwei feste Programme: **Heiß** (nur Ofen) und **Feucht** (Ofen plus Verdampfer), jedes mit gespeicherten Werten. Typische Laufzeit 3 h; meist wird vorher von Hand ausgeschaltet.
- Seltener: freie Werte für einen Lauf („Frei starten“) oder gespeicherte Programmwerte ändern.
- **Lüften:** Beim Ausschalten startet der Ofen-Standard (Lüfter und Nachheizen) nicht. Die Steuerung merkt sich „noch nicht gelüftet“ und lüftet auf Tastendruck, per MQTT oder automatisch nach dem Wartetimer (Heizung auf 40 °C, Lüfter 45 min).

## 3. Bedienprinzipien
- Passt eine Liste nicht auf die Seite, ist das letzte Element angeschnitten und rechts steht ein Scrollbalken (Web: zusätzlich ein Schatten am Rand).
- Wenige klare Zustände, jeder Bildschirm zeigt nur ein oder zwei Dinge.
- Ein Tipp zum Start: in AUS zwei große Starttasten (plus Zahnrad).
- Beim Aufheizen zählen die Ist-Werte, danach ist die Restzeit die größte Zahl.
- **Aus** ist immer eine Berührung entfernt, ohne Bestätigung.
- Einstellungen hinter einem kleinen Zahnrad, damit im Alltag nichts versehentlich verstellt wird.
- Werte per Plus/Minus (und Kreisgeste) statt Tastatur. Hoher Kontrast, große Ziffern, lesbar aus zwei Metern.

## 4. Zustände

| Zustand | Bedeutung | Anzeige | Tasten |
| --- | --- | --- | --- |
| AUS | Sauna aus | zwei große Starttasten Heiß und Feucht | Heiß, Feucht, Zahnrad |
| WARTET_AUF_LÜFTUNG | nach dem Ausschalten, noch nicht gelüftet | wie AUS, dazu gelber Hinweis mit Restzeit bis zum automatischen Lüften | Jetzt lüften, Überspringen, Heiß, Feucht, Zahnrad |
| AUFHEIZEN | Programm läuft, Ziele noch nicht erreicht | Ist-Temperatur und Ist-Feuchte mit Balken zum Ziel, darunter die Restzeit | Aus, Zahnrad |
| BETRIEBSBEREIT | Ziele erreicht | gleiche Karten, Haken „bereit“ in der Statusleiste | Aus, Zahnrad |
| LÜFTEN_NACHHEIZEN | Heizung auf 40 °C, Lüfter läuft, Countdown | Countdown groß, Ist-Temperatur klein | Abbrechen, Zahnrad |

Schlafmodus und Fehleranzeige laufen parallel zum Automaten.

- **Werte als Karten:** Temperatur und Feuchte nebeneinander, darunter die Restzeit in voller Breite, unten die Aus-Taste. Alle Zahlen in derselben Größe (68 px, dreistellig 48 px), rechts daneben Symbol über Einheit, darunter Ziel und Balken. Antippbare Karten haben einen hellen Rahmen. Ein Tipp auf einen Sollwert öffnet direkt dessen Dialog; Zurück und Fertig führen zur Startseite. Bei Heiß ist die Feuchte inaktiv (grauer Ist-Wert ohne Ziel und Balken).
- **Heizprognose:** Ist das Heizmodell aktiv und gültig, zeigt die Restzeitkarte beim Aufheizen die Zeit bis „bereit“ und „bereit ca. hh:mm Uhr“; der Balken läuft von rechts.
- **„Nächster“:** In AUS trägt das Programm, das nicht zuletzt bis „bereit“ gekommen ist, ein schräges gelbes Klebeband „Nächster“ (nicht in WARTET; abschaltbar mit `-DNEXT_PROGRAM_HINT=0`, ohne Verdampfer ist es immer aus). Ist der Zeitstart aus, wird dieses Programm dort auch vorgewählt, sobald ein Gang „bereit“ erreicht; eine eigene Wahl danach bleibt.
- **Zeitstart scharf:** Auf der Startseite steht links in der Leiste statt „Aus“ ein gelber Chip mit Wecker, Zielzeit und Programmsymbol. Antippen öffnet die Zeitsteuerung.

## 5. Übergänge
- AUS oder WARTET, Heiß oder Feucht: AUFHEIZEN.
- AUFHEIZEN, Ziel erreicht (bei Feucht auch die Feuchte): BETRIEBSBEREIT. Es gibt **keinen** Rückweg nach AUFHEIZEN, auch wenn die Werte nach Aufguss oder offener Tür sinken (verhindert Flattern).
- AUFHEIZEN oder BETRIEBSBEREIT, Aus oder Zeit abgelaufen: WARTET_AUF_LÜFTUNG, der Wartetimer startet.
- WARTET: Jetzt lüften, MQTT-Auslöser oder Timer-Ablauf: LÜFTEN_NACHHEIZEN. Überspringen: AUS (Merker gelöscht).
- LÜFTEN_NACHHEIZEN: Abbrechen oder Countdown-Ablauf: AUS, Merker gelöscht.
- Der Merker „ungelüftet“ überlebt einen Neustart. Manuelles Lüften geht jederzeit aus dem Menü.
- Zahnrad aus jedem Zustand: Menü; Programm und Timer laufen weiter, Zurück führt in den Zustand davor.

## 6. Werte und Grenzen
- Heiß: Temperatur, Laufzeit (3 h). Feucht: zusätzlich Zielfeuchte.
- Wartetimer vor automatischem Lüften 1:00 h, Lüftdauer 0:45 h, Nachheiztemperatur 40 °C (unter „System“ änderbar).
- **Summenregel:** Temperatur + Feuchte höchstens 140 (nur bei Feucht). Die Oberfläche verringert beim Übernehmen den **anderen** Wert; der Controller und MQTT lehnen Überschreitungen ab (`VALUE_INVALID`).
- Grenzen: Temperatur 40–110 °C (auch Nachheiztemperatur 40–60 °C), Feuchte 20–100 %, Dauer 1–240 min (`docs/de/sicherheit.md`).

## 7. Menü und Einstellungen
Menü (Zahnrad): Programm, Zeitstart, Jetzt lüften (nur mit Lüfter; im Betrieb gesperrt, in LÜFTEN „Lüften abbrechen“), System, Info. Bei Wasserwarnung steht oben die gelbe Zeile „Wasser aufgefüllt“.

1. **Programm** (nur aus AUS und WARTET): Heiß, Feucht, Frei starten. Änderungen an Heiß und Feucht werden gespeichert. „Frei starten“ hat zusätzlich eine große Taste „Starten“, Feuchte „aus“ heißt nur Ofen; die Werte gelten für diesen Lauf und werden als Startwerte gemerkt. Im Betrieb (Zahnrad) zeigt die Liste direkt die Zielwerte des laufenden Gangs; als Zeit gilt die **Restzeit**. Änderungen gelten nur für diesen Gang.
2. **Wert ändern:** der Wert groß in der Mitte, darum ein Ring für die Lage im Bereich (Orange Temperatur, Blau Feuchte, Schwarz Zeit), Minus und Plus, unten „Fertig“; „←“ verwirft. Gedrückt halten wiederholt schneller. Zusätzlich **Kreisgeste**: Kreisen im Uhrzeigersinn erhöht, dagegen verringert (Fläche über dem Ring, ab 28 px Abstand zur Mitte, je `270° / Schrittzahl` ein Schritt); in der Web-Seite nur Plus/Minus. Helligkeitswerte wirken im Dialog sofort, Zurück ohne Fertig stellt den gespeicherten Wert wieder her. Keine Erklärtexte, keine Angabe von Schrittweite oder Bereich.
3. **Zeitstart:** Aktiv (Schiebeschalter), Programm (zwei Kacheln Heiß/Feucht), Fertig um (Uhrzeit-Dialog: Stunde 1er-, Minute 5er-Schritte), Start ca. (errechnet), Zuletzt (Ergebnis des letzten Versuchs). Verhalten und Grenzen: `docs/de/sicherheit.md`.
4. **System:** Lüften nach, Lüftdauer, Nachheiztemperatur, Display aus nach, Uhr bei aus (Schalter), Helligkeit normal und gedimmt, Kindersicherung (Schalter, Abschnitt 12), Neustart (breiter Taster, der erste Tipp fragt nach, der zweite löst aus). Ab sechs Zeilen kompakte, scrollbare Liste.
5. **Info** (nur Anzeige): Bus, Wasser, Tür, WLAN, IP-Adresse, MQTT, Firmware (Versionsnummer aus `VERSION`). Warnungen gelb, Störungen rot. Erreichbar über das Menü und per Tipp auf ein Symbol der Statusleiste (die zugehörige Zeile wird sichtbar gescrollt).

Senden und Analyse auf dem Bus gibt es nur in der Web-Entwickleransicht (`/analyse`), nicht auf dem Display.

## 8. Gestaltung
- Weißer Hintergrund, schwarze Schrift und Symbole als dünne Linien, Grau nur für Nebenwerte. Symbole: Flamme (Heiß), Tropfen (Feucht), Thermometer, Timer (Restzeit), Lüfter, Zahnrad, WLAN, Aus, Haken, Warndreieck.
- Tasten: schwarzer Rahmen auf Weiß; Aus und Abbrechen dezent (hellgrauer Rahmen), aber immer sichtbar.
- Farben nur mit fester Bedeutung:

| Farbe | Bedeutung | Einsatz |
| --- | --- | --- |
| Orange | Wärme | Flamme, Temperaturbalken |
| Blau | Feuchte | Tropfen, Feuchtebalken |
| Gelb | Achtung | Fläche mit schwarzem Inhalt: „Sauna ungelüftet“, Wasser leer, Tür offen, Zeitstart-Chip, „Nächster“ |
| Rot | Störung | rote Fläche mit weißer Schrift: Statusleiste und Störungsmeldung |

- „Bereit“ ist schwarz (Haken plus Text), Lüften und Nachheizen ohne Farbe. Restzeit: Timer-Symbol und schwarzer, rückwärts laufender Balken (10 px, rund).
- Das Backlight wird gedimmt statt eines Nachtmodus.
- **Effekte** (`lib/sauna_lvgl/effects.*`, Overlay über der Ansicht, nicht antippbar, kein Eingriff in Bedienung oder Anlage): oranger Schein um die Temperaturkarte, solange der Ofen heizt; Blasen in der Feuchtekarte, solange der Verdampfer heizt; einmal Konfetti beim Wechsel von „Heizt auf“ zu „Bereit“. Sie laufen nur auf der Startseite in diesen Zuständen; der Takt (50 ms, beim Konfetti 33 ms) ist nur dann aktiv. Das Konfetti schießt aus zwei Kanonen unten nach oben und segelt langsam herab.
- **Update-Bildschirm:** Sobald ein Over-the-Air-Update beginnt, zeigt das Display „Update läuft“ (nicht antippbar). Er verschwindet mit dem Neustart, nach einem gemeldeten Fehler oder spätestens nach 2 Minuten.

## 9. Bauvarianten: ohne Verdampfer, Lüfter, Licht
**Ohne Verdampfer** (`-DHAS_STEAMER=0`):
Eine große Taste **Start** (Standardprogramm), keine Feuchtekarte: Temperatur in voller Breite (große Zahl), darunter die Restzeit. Statusleiste „Heizt auf“ / „Bereit“ ohne Programmname. Programmmenü „Standard“ und „Frei starten“ ohne Feuchte, Zeitstart ohne Programmzeile. Der Controller lehnt Feuchtewerte und das Programm Feucht ab. Bilder: `docs/img/ui-display-ohne-verdampfer.de.png`.

**Ohne Lüfter** (`-DHAS_FAN=0`): Die Zustände WARTET_AUF_LÜFTUNG und LÜFTEN_NACHHEIZEN entfallen, nach dem Ausschalten (auch durch die Leerlauf-Abschaltung) steht die Steuerung sofort auf AUS. Kein Menüpunkt „Jetzt lüften“, keine Systemzeilen zum Lüften und Nachheizen. Den Nachlauf der LE beendet die Steuerung mit `8C`; damit entfällt auch dessen Trocknungsheizung.

**Licht** (Standard, abschalten mit `-DHAS_LIGHT=0`): Lampe in der Statusleiste der Startseite, Tipp schaltet um, ohne Code. „System“ → „Lichtautomatik“: Das Licht geht beim Programmstart an und so viele Minuten nach Programmende aus (Vorgabe 10 min; Stufen „aus“, 0 bis 60 min; 0 = aus mit dem Programmende, „aus“ = keine Automatik); der Wert-Dialog erklärt den gewählten Wert. Außerhalb eines Programms von Hand eingeschaltetes Licht bleibt an. Schalten von Hand hat Vorrang und beendet die laufende Nachlaufzeit. Nach einem Neustart der Steuerung bleibt das Licht, wie es ist. Sind Warnsymbole, Schloss oder Abgleichslicht sichtbar und wird der Platz knapp, fehlen „WLAN ok“ und „MQTT ok“ in der Leiste.

**Haptik** (Standard aus, `-DHAS_HAPTIC=1`, nur Display): Vibration beim Drücken und Loslassen jeder Taste, die dabei die Farbe ändert (Heiß und Feucht auf der Startseite und beim Warten aufs Lüften mit eigenem Effekt), und beim Drehrad je Wertänderung, höchstens alle 70 ms. Gesperrte Tasten, die weckende Berührung, Bedienung über Web oder MQTT und „bereit“ vibrieren nicht. Effekte: `firmware/lib/sauna_ui/haptic.h`.

## 10. Schlafmodus
- In AUS geht das Display nach der eingestellten Zeit aus (Backlight), eine Berührung weckt es. Mit „Uhr bei aus“ zeigt es stattdessen gedimmt eine Analoguhr (weiß auf schwarz, Sekundenzeiger rot); ohne gültige Uhrzeit bleibt es aus. In WARTET und in allen laufenden Zuständen wird nur gedimmt.
- Die weckende Berührung (und jede weitere in den folgenden 800 ms) löst **keine** Taste aus, damit kein Tipp auf das dunkle Display ein Programm startet (`UiController::tastenGesperrt`).
- Eine Störung oder Warnung weckt das Display. Bus, WLAN und MQTT laufen weiter.

## 11. Fehleranzeige und Statusleiste
Schmale Leiste oben, nur Symbole, keine Erklärtexte. Auf der Startseite ist jedes Symbol antippbar und öffnet die Info-Seite; auf Unterseiten sind sie reine Anzeige. Ein Merker je Fehler, parallel zum Automaten.

| Symbol | Zustand | Darstellung |
| --- | --- | --- |
| Wasserbehälter, durchgestrichen | Verdampfer leer | gelbes Chip, sonst unsichtbar |
| Tür, offen | Tür offen | gelbes Chip |
| MQTT | verbunden / getrennt (nur wenn MQTT aktiv) | schwarz / hellgrau durchgestrichen |
| WLAN | verbunden / getrennt | schwarz / hellgrau durchgestrichen |
| Warndreieck links | Keine Verbindung zur Leistungseinheit | ganze Leiste rot, nur das Dreieck; Werte grau (veraltet) |

- **Abgleichslicht:** Controller und Leistungseinheit sind zwei Automaten, die LE setzt einen Befehl erst nach einigen Sekunden um. Die Ansicht folgt sofort dem Controller; solange die LE den Befehl nicht umgesetzt hat, blinkt ein kleines amberfarbenes Licht (1 Hz) links von den Symbolen, nach 45 s ohne Wirkung steht ein rotes Dauerlicht.
- **Hinweis** (WLAN, MQTT): Sauna läuft lokal weiter. **Warnung** (Wasser leer, Tür offen): gelbes Symbol. **Störung** (Bus weg): rote Leiste, Tipp auf das Dreieck öffnet Info, auf Unterseiten bleibt Zurück erreichbar. Hinweise und Störungen verschwinden mit der Ursache, ebenso „Tür offen“; „Wasser leer“ bleibt bis zur Bestätigung.
- **Wasser leer:** Feucht ist nicht wählbar, die Leistungseinheit schaltet die Verdampferheizung selbst ab, Heiß bleibt möglich. Die Warnung bleibt, bis das Auffüllen bestätigt wird (Tipp auf das Symbol, Info-Zeile „aufgefüllt?“, Menüzeile „Wasser aufgefüllt“ oder MQTT `cmd/water_refilled`); der Planer quittiert den Alarm an der LE und startet die Feuchte neu.
- **Tür offen:** Der Türsensor wird nur beim Programmstart geprüft und sperrt nur den Fernstart (Web, MQTT). Am Display wird die Tür nur angezeigt. Ohne Sensor oder bei unbekanntem Zustand entfällt die Prüfung (Fernstart bei unbekanntem Zustand gesperrt, `docs/de/mqtt.md`).
- **Busausfall:** Die Steuerung greift im Betrieb nicht ein und zeigt nur an; nach Wiederkehr läuft das Programm weiter. Die LE behält ihren Übertemperaturschutz, die eigene Steuerung ist nie die einzige Sicherheitseinrichtung.
- Kurze Rückmeldungen auf nicht ausführbare Klicks erscheinen 5 s als Meldung (an Display und Web gleich über der unteren Taste, Tipps gehen hindurch; Farbe nach Art, siehe Tabelle unten; „Tür offen“, „Verdampfer nachfüllen“, „Wert nicht zulässig“, „Keine Verbindung zur Leistungseinheit“).

| Meldungsart | Farbe | Meldungen |
| --- | --- | --- |
| Info: erledigt | weiß auf Schwarz | Kindersicherung ein, Kindersicherung aus, Wasser bestätigt, Keine Wasserwarnung |
| Warnung: nicht ausgeführt, behebbar | schwarz auf Gelb | Tür offen, Türsensor ohne Meldung, Verdampfer nachfüllen, Wert nicht zulässig, Keine Reaktion (nur Web); bei der Code-Eingabe „Falscher Code“ und „Codes ungleich“ |
| Störung: Anlage nicht erreichbar | weiß auf Rot | Keine Verbindung zur Leistungseinheit |

## 12. Kindersicherung
4-stelliger Code, ein- und ausgeschaltet unter „System“ (beim Einschalten zweimal eingeben; zum Ändern aus- und wieder einschalten). Ist sie aktiv, zeigt die Leiste ein Schloss (auf der Startseite antippbar, öffnet „System“); bei scharfem Zeitstart schaut es halb hinter dem Zeitstart-Chip hervor. Sind dabei zugleich „Wasser leer“ und „Tür offen“ zu zeigen, entfällt das Programmsymbol im Chip.

- **Code nötig:** Start (Heiß, Feucht, Frei starten), „Jetzt lüften“, Zeitstart scharf schalten oder einen scharfen Zeitstart ändern, Sicherung ausschalten.
- **Ohne Code:** Aus, Abbrechen, Überspringen, Zeitstart ausschalten, Werte ändern (auch im Betrieb), das automatische Lüften.
- **Display und Web** verlangen denselben Code mit gemeinsamem Fehlerzähler. **MQTT** bleibt ohne Code (Automationen).
- **Tür zuerst:** Beim Fernstart (Web) wird die Tür vor der Code-Eingabe geprüft; das Display startet wie bisher unabhängig von der Tür.
- **Eingabe:** Vollbild mit Ziffernfeld, eine Ziffer zählt schon beim Aufsetzen des Fingers; Prüfung nach der vierten Ziffer. Abbruch mit ✕, nach 30 s ohne Tipp oder wenn sich der Zustand ändert.
- **Gegen Ausprobieren:** nach 5 Fehlversuchen 1 min Sperre, dann 5 min, dann jeweils 15 min. Der Zähler liegt im Flash; nach einem Neustart beginnt die Sperre von vorn.
- Code und Ziffern erscheinen weder in Log, `/state`, `/ui` noch in MQTT.
- **Code vergessen:** `python -I firmware/scripts/fw.py pinreset --host <IP>` (OTA-Passwort) oder per USB `--port <Port>` bzw. `fw.py usb --pin-reset`.

Die Kindersicherung ist ein Bedienschutz, keine Sicherheitseinrichtung.
