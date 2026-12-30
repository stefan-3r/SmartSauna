# Changelog

Versionen nach [Semantic Versioning](https://semver.org). Englisch: [CHANGELOG.md](CHANGELOG.md)

## 0.9.1

### Fehlerbehebungen 🐛
* Das Symbol „Tür offen“ erscheint in der Statusleiste in jedem Zustand, nicht nur bei „Aus“ und „bereit“

## 0.9.0

### Inkompatible Änderungen ⚠️
* **Schreibmodus neu einschalten:** Der Schalter ist aus der eigenen Datei write_mode.ini nach `[write_mode]` in `firmware/platformio.ini` gezogen
* **MQTT `status/plant`:** `bus-live` heißt jetzt `LIVE`, `bus-observation` heißt `OBSERVATION`
* **`GET /state`:** ist jetzt wie die MQTT-Topics gegliedert, mit denselben Namen und Werten. Beispiel: `"state":"AUFHEIZEN"` wird zu `"status":{"state":"HEATING_UP"}`
* **ArduinoOTA (espota) und das Env `ota` sind entfernt:** Updates laufen nur noch über HTTP-OTA (`fw.py ota`)
* **Eigene Übersetzungen:** Die Sprachschlüssel sind neu gegliedert. Dateien für 0.8.0 müssen angepasst werden, sonst bricht der Build ab

### Neue Funktionen 💫
* Saunalicht: Taste an Display und Web und eine Automatik (an beim Programmstart, aus nach Programmende), MQTT `cmd/light` und `output/light`
* Lüfter und Licht sind jetzt beim Bauen konfigurierbar (`HAS_FAN`, `HAS_LIGHT`)
* Der Zeitstart wählt das „Nächster“-Programm vor, sobald ein Gang „bereit“ erreicht

### Sonstiges ☀️
* Der Kasten beim Warten aufs Lüften ist blassgelb statt warngelb
* Die Contributing-Anleitung erklärt, wie man Übersetzungen beisteuert

### Fehlerbehebungen 🐛
* Ein Zeitstart verfällt, wenn die Sauna zur Startzeit schon läuft, statt scharf zu bleiben

## 0.8.0

### Neue Funktionen 💫
* Display und Web-Oberfläche auf Deutsch oder Englisch, Wahl beim Bauen (`lang = en` in `platformio.ini`, Standard Deutsch)
* Eigene Sprachen mit einer einzigen Textdatei in `firmware/lang/`, ohne Codeänderung; der Bau prüft Länge, Platzhalter und Zeichen

### Sonstiges ☀️
* Meldungen sehen auf Display und Web jetzt gleich aus, sind nach Art gefärbt (Info, Warnung, Störung) und lassen Tipps durch
* README-Bilder auf Englisch und Deutsch

## 0.7.0

### Neue Funktionen 💫
* Kindersicherung: 4-stelliger Code vor dem Einschalten, an Display und Web-Oberfläche (unter „System“); Sperre nach 5 Fehlversuchen. MQTT bleibt davon unberührt
* Ein Tipp auf das Schloss auf der Startseite öffnet „System“, dort lässt sich die Kindersicherung ausschalten
* Code vergessen: Zurücksetzen mit `fw.py pinreset` über das Netzwerk oder USB
* Display: Analoguhr im Ruhezustand (Schalter „Uhr bei aus“ unter „System“, Standard ein)

### Sonstiges ☀️
* Lange Listen zeigen einen Scrollbalken und behalten ihre Scrollposition
* Info-Seite zeigt, wie viele Commits der Stand nach dem Release liegt
* ioBroker-Skript: `door_open` wird in InfluxDB als Zahl gespeichert (neue Skriptfassung einmal starten)

## 0.6.0

### Neue Funktionen 💫
* Display: Heiz-Glühen, Dampfblasen und Konfetti, wenn die Sauna bereit ist
* Display: Bildschirm „Update läuft“ beim Over-the-Air-Update
* Info-Seite zeigt die Versionsnummer
* ioBroker: Skript für die MQTT-Datenpunkte (`tools/iobroker/`): Namen, Einheiten, Rollen, `reachable` als boolean und InfluxDB-Aufzeichnung der Heizkurve, falls `influxdb.0` vorhanden

### Sonstiges ☀️
* Genauere Vorhersage „bereit ca.“ im Feuchtbetrieb
* Eingabegrenzen jetzt wie an der Leistungseinheit: ab 40 °C und 20 % Feuchte
