# Changelog

Versionen nach [Semantic Versioning](https://semver.org). Englisch: [CHANGELOG.md](CHANGELOG.md)

## 0.6.0

### Neue Funktionen 💫
* Display: Heiz-Glühen, Dampfblasen und Konfetti, wenn die Sauna bereit ist
* Display: Bildschirm „Update läuft“ beim Over-the-Air-Update
* Info-Seite zeigt die Versionsnummer
* ioBroker: Skript für die MQTT-Datenpunkte (`tools/iobroker/`): Namen, Einheiten, Rollen, `reachable` als boolean und InfluxDB-Aufzeichnung der Heizkurve, falls `influxdb.0` vorhanden

### Sonstiges ☀️
* Genauere Vorhersage „bereit ca.“ im Feuchtbetrieb
* Eingabegrenzen jetzt wie an der Leistungseinheit: ab 40 °C und 20 % Feuchte
