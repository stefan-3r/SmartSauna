# Changelog

Versionen nach [Semantic Versioning](https://semver.org). Englisch: [CHANGELOG.md](CHANGELOG.md)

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
