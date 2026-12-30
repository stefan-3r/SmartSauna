# MQTT-Anbindung

Umgesetzt in `firmware/lib/sauna_mqtt` (reiner Vertrag, Tests `test/test_mqtt`) und `firmware/platform/esp32/mqtt_adapter.*` (esp-mqtt).
Der ESP verbindet sich mit eigenem Benutzer zum Broker (`<broker>:1883`). Zugangsdaten stehen nur in `secrets.h`.
Gegenstück zu `docs/de/architektur.md`, Abschnitt 4 (`Cmd`/`CmdResult`/`Snapshot`).

## Konfiguration
In `firmware/include/secrets.h` (gitignored), Vorlage `secrets.example.h`: `MQTT_HOST` (ohne ist MQTT aus), optional `MQTT_PORT` (1883), `MQTT_USER`, `MQTT_PASSWORD`, `MQTT_PREFIX` (`sauna`).
Verbindung unverschlüsselt (`mqtt://`, wie die übrigen Geräte im Haus-LAN). Saubere Sitzung, QoS 0, Keepalive 30 s, automatische Wiederverbindung alle 5 s.
Status: `status`-Zeile im Log enthält `mqtt=aus|ja|nein`.

## Struktur
Alle Topics englisch, nach Ordnern gruppiert: `<prefix>/status|climate|timer|output|safety/<feld>` (Zustand, retained, nur bei Änderung), `<prefix>/cmd/<name>` (Befehle), `<prefix>/in/<name>` (Eingänge, Sensorwerte aus ioBroker), `<prefix>/result`, `<prefix>/online`.
Ungültige Ist-Werte werden nicht gesendet (der letzte Wert bleibt stehen; `safety/bus_ok` zeigt Busausfall). Nur `safety/door_open` kann `null` sein. Ist-Werte, `remaining_seconds` und `remaining_time` höchstens alle 10 s. Nach (Wieder-)Verbindung wird alles neu gesendet.
`<prefix>/online`: `online`, bei Abbruch per Last Will `offline` (retained). `system/ip_address` ist die letzte bekannte IP (retained, wird ohne WLAN nicht gelöscht) und `system/firmware_version` der Firmware-Stand.

**Timer:** `timer/kind` sagt, was der Timer zählt (Programmlaufzeit, Wartezeit vor dem Lüften, Lüftdauer, oder nichts). `timer/remaining_seconds` ist die einzige Quelle, `timer/remaining_time` ("H:MM", in `OFF` `--`) nur dieselbe Zahl zur Anzeige.
**Lüftung offen:** `status/ventilation_pending` ist der im Flash gespeicherte Merker "ungelüftet" (gesetzt beim Ausschalten, gelöscht bei Überspringen, Abbrechen und Ablauf des Lüftens, übersteht Neustart). Er ist nicht dasselbe wie der Zustand `WAITING_FOR_VENTILATION`: er bleibt auch gesetzt, wenn in der Wartezeit ein neues Programm startet.
**Sicherheit:** `safety/door_open` (`null` ohne Türsensor oder bei unbekanntem Zustand), `safety/water_empty` (Wasser leer, von der Leistungseinheit gemeldet; bleibt `true` bis zur Bestätigung mit `cmd/water_refilled` oder am Gerät, sperrt nur den Feuchtebetrieb), `safety/bus_ok`. Die Firmware prüft Tür, Bus und Wasser beim Start ohnehin und antwortet mit `DOOR_OPEN`, `DOOR_UNKNOWN`, `BUS_FAILED` oder `WATER_EMPTY`; ioBroker kann zusätzlich vor dem Befehl selbst prüfen (doppelte Sicherheit).

`GET /state` des ESP ist genauso gegliedert: `sauna/status/state` steht dort unter `status.state`, mit denselben Werten (Zahlen und Wahrheitswerte als JSON-Typen). `debug` und die Diagnosefelder daneben gehören nicht zum Vertrag.

<!-- OBJEKTE:START -->
### Zustand (Firmware → Broker, retained)

| Topic | Typ | Einheit | Name | Beschreibung |
| --- | --- | --- | --- | --- |
| `sauna/online` | string |  | Erreichbarkeit | online, solange die Sauna am Broker hängt; offline bei Abbruch (Last Will, retained) Werte: `online` = Online, `offline` = Offline. |
| `sauna/result` | string |  | Ergebnis letzter Befehl | Antwort auf den letzten Befehl als BEFEHL:ERGEBNIS, z. B. START:OK oder START:DOOR_OPEN (nicht retained) |
| `sauna/status/state` | string |  | Zustand | Betriebszustand der Steuerung Werte: `OFF` = Aus, `WAITING_FOR_VENTILATION` = Wartet auf Lüftung, `HEATING_UP` = Heizt auf, `READY` = Betriebsbereit, `VENTILATING_REHEATING` = Lüftet und heizt nach. |
| `sauna/status/program` | string |  | Programm | Laufendes Programm Werte: `NONE` = Keines, `HOT` = Heiß, `HUMID` = Feucht, `CUSTOM` = Frei. |
| `sauna/status/ventilation_pending` | boolean |  | Lüftung offen | true: Sauna wurde benutzt und noch nicht gelüftet (übersteht Neustart) |
| `sauna/status/sync` | string |  | Abgleich mit Leistungseinheit | OK: die Leistungseinheit hat den letzten Befehl umgesetzt, PENDING: sie setzt ihn noch um (Ofen, Verdampfer, Lüften; Display und Web blinken), FAULT: sie setzt ihn nach 45 s nicht um. Nur im Schreibmodus (LIVE), sonst immer OK. Für Meldungen (READY, Ansage) auf OK warten Werte: `OK` = im Soll, `PENDING` = wird umgesetzt, `FAULT` = nicht umgesetzt. |
| `sauna/status/plant` | string |  | Betriebsart | LIVE: Schreibmodus aktiv (ESP steuert die LE), OBSERVATION: nur Beobachtung am echten Bus, SIM: Simulation |
| `sauna/climate/temperature_actual` | number | °C | Temperatur Ist | Gemessene Temperatur, bei ungültigem Wert keine Nachricht (alter Wert bleibt), höchstens alle 10 s |
| `sauna/climate/humidity_actual` | number | % | Feuchte Ist | Gemessene Feuchte, bei ungültigem Wert keine Nachricht (alter Wert bleibt), höchstens alle 10 s |
| `sauna/climate/temperature_target` | number | °C | Temperatur Soll | Zieltemperatur des laufenden Programms, 0 wenn aus |
| `sauna/climate/humidity_target` | number | % | Feuchte Soll | Zielfeuchte des laufenden Programms, 0 = keine Feuchte |
| `sauna/timer/kind` | string |  | Timer-Art | Was der Timer gerade zählt Werte: `NONE` = Kein Timer, `RUNTIME` = Programmlaufzeit, `WAIT_TIMER` = Wartezeit vor dem Lüften, `VENTILATION` = Lüftdauer. |
| `sauna/timer/remaining_seconds` | number | s | Restzeit in Sekunden | Restzeit des Timers (Art siehe timer.kind), 0 wenn aus, höchstens alle 10 s |
| `sauna/timer/remaining_time` | string |  | Restzeit | Restzeit als H:MM zur Anzeige, -- wenn aus (leere Werte würde ioBroker als NaN zeigen) |
| `sauna/status/eta_model` | boolean |  | Vorhersage-Modell aktiv | true: Heizmodell für die Vorhersage "bereit ca." ist eingeschaltet (cmd.eta_model); erst dann gelten timer.eta_minutes und status.ready_at |
| `sauna/status/ready_at` | string |  | Bereit um | Voraussichtliche Uhrzeit HH:MM, zu der das Aufheizen abgeschlossen ist; -- ohne Prognose, ohne aktives Modell oder ohne Uhrzeit (SNTP) |
| `sauna/timer/eta_minutes` | number | min | Bereit in | Prognose des Heizmodells: Minuten bis das Aufheizen abgeschlossen ist (Temperatur und bei Feucht die Feuchte), 0 ohne Prognose oder ohne aktives Modell; höchstens alle 30 s |
| `sauna/schedule/enabled` | boolean |  | Zeitstart scharf | true: Zeitstart ist scharf (einmalig; nach Start oder Verfall false) |
| `sauna/schedule/time` | string |  | Zeitstart Zielzeit | Zielzeit HH:MM, zu der die Sauna bereit sein soll |
| `sauna/schedule/program` | string |  | Zeitstart Programm | Programm des Zeitstarts Werte: `HOT` = Heiß, `HUMID` = Feucht. |
| `sauna/schedule/start_at` | string |  | Zeitstart Startzeit | Errechnete Startzeit HH:MM (Zielzeit minus Heizprognose, höchstens einmal je Minute); -- wenn nicht scharf |
| `sauna/schedule/auto_started` | boolean |  | Zeitstart hat gestartet | true: das laufende Programm hat der Zeitstart gestartet (fällt mit dem Programmende; für eine Benachrichtigung auf true reagieren) |
| `sauna/schedule/result` | string |  | Zeitstart Ergebnis | Ergebnis des letzten Versuchs; EXPIRED_*: der Start ist ausgefallen und der Zeitstart schaltet sich aus (kein Nachholen) Werte: `NONE` = Kein Ergebnis, `STARTED` = Gestartet, `EXPIRED_STATE` = Verfallen: Sauna lief schon, `EXPIRED_DOOR` = Verfallen: Tür offen, `EXPIRED_WATER` = Verfallen: Wasser leer, `EXPIRED_BUS` = Verfallen: Bus ausgefallen, `EXPIRED_VALUE` = Verfallen: Wert unzulässig. |
| `sauna/output/heater` | boolean |  | Ofen | Ofen-Schaltbit der Leistungseinheit (Befehl an; nicht das Heizbit, das beim Regeln auf Soll abfällt) |
| `sauna/output/steamer` | boolean |  | Verdampfer | Verdampfer-Schaltbit der Leistungseinheit (nicht das Heizbit) |
| `sauna/output/fan` | boolean |  | Lüfter | Lüfter an |
| `sauna/output/light` | boolean |  | Licht | Saunalicht an (Ausgang der Leistungseinheit) |
| `sauna/safety/door_open` | boolean |  | Tür offen | true: Tür offen, false: zu, null: kein Türsensor oder Zustand unbekannt (in.door zu lange nicht gekommen oder unknown). Fernstart (MQTT, Web) wird bei offen und unbekannt abgelehnt, das Display nicht |
| `sauna/safety/water_empty` | boolean |  | Wasser leer | true: Wassertank leer, Feuchtebetrieb gesperrt |
| `sauna/safety/idle_shutdown` | boolean |  | Leerlauf-Abschaltung | true: die Sauna hat sich selbst ausgeschaltet, weil im Fenster von Start + 10 min bis Bereit + 30 min niemand die Tür geöffnet hat (braucht Türsensor); false beim nächsten Start (für eine Benachrichtigung auf true reagieren) |
| `sauna/safety/bus_ok` | boolean |  | Bus in Ordnung | false: keine frischen Daten von der Leistungseinheit, Start gesperrt |
| `sauna/system/ip_address` | string |  | IP-Adresse | Letzte bekannte IP-Adresse der Sauna (retained: bleibt nach Offline stehen; ob die Sauna erreichbar ist, zeigt online) |
| `sauna/system/firmware_version` | string |  | Firmware | Stand der Firmware (kurzer Commit-Hash, * = mit lokalen Änderungen gebaut) |
| `sauna/system/chip_temperature` | number | °C | Chip-Temperatur | Temperatur des ESP32 (interner Sensor, geglättet, nach Kalibrierung mit cmd.calibrate_chip_temp), höchstens alle 30 s; ohne gültige Messung keine Nachricht |
| `sauna/system/chip_overheat` | boolean |  | ESP32 überhitzt | true ab 70 °C Chip-Temperatur, false wieder unter 65 °C (Hysterese); sofort bei Änderung |
| `sauna/system/reset_reason` | string |  | Neustart-Grund | Grund des letzten ESP32-Neustarts: POWERON, SW, PANIC, INT_WDT, TASK_WDT, WDT, BROWNOUT, EXT, DEEPSLEEP, SDIO, UNKNOWN (retained; wird nach jedem Neustart und jeder MQTT-Verbindung neu gesendet; alles außer POWERON und SW ist eine Störung) |
| `sauna/system/heap_min` | number | B | Heap Minimum | Kleinster freier Heap seit dem Start (Tiefstwert), höchstens alle 60 s; fällt der Wert dauerhaft, droht ein Speicherengpass |
| `sauna/system/heap_block_min` | number | B | Heap größter Block Minimum | Kleinster größter zusammenhängender Heap-Block seit 30 s nach dem Start (Zerstückelung), höchstens alle 60 s; erst nach 30 s Laufzeit gesendet |
| `sauna/system/stack_min` | number | B | Stack-Reserve Minimum | Kleinste freie Stack-Reserve aller Tasks (bus, control, ui, net) seit dem Start, höchstens alle 60 s; unter 1000 B Stack der betroffenen Task vergrößern (Details in /state diag.stack_frei) |

### Befehle und Eingänge (Broker → Firmware, nie retained)

| Topic | Typ | Einheit | Name | Beschreibung |
| --- | --- | --- | --- | --- |
| `sauna/cmd/start_hot` | boolean |  | Start Heiß | true: Festprogramm Heiß starten (Werte aus der Konfiguration) Beispiel: `true` |
| `sauna/cmd/start_humid` | boolean |  | Start Feucht | true: Festprogramm Feucht starten (Werte aus der Konfiguration) Beispiel: `true` |
| `sauna/cmd/start_custom` | string |  | Start Frei | Freies Programm als JSON, alle drei Felder Pflicht; humidity 0 = nur Ofen Beispiel: `{"temperature":60,"humidity":40,"minutes":30}` |
| `sauna/cmd/stop` | boolean |  | Ausschalten | true: ausschalten (in der Lüftung: abbrechen) Beispiel: `true` |
| `sauna/cmd/ventilate_now` | boolean |  | Jetzt lüften | true: Lüften sofort starten (aus Aus oder Wartezeit) Beispiel: `true` |
| `sauna/cmd/skip_ventilation` | boolean |  | Lüften überspringen | true: Wartezeit beenden ohne zu lüften Beispiel: `true` |
| `sauna/cmd/cancel_ventilation` | boolean |  | Lüften abbrechen | true: laufende Lüftung abbrechen Beispiel: `true` |
| `sauna/cmd/water_refilled` | boolean |  | Wasser aufgefüllt | true: Wasserbehälter ist wieder gefüllt (hebt die Wasserwarnung auf, die Feuchte läuft neu an; ohne Warnung WRONG_STATE) Beispiel: `true` |
| `sauna/cmd/light` | boolean |  | Licht schalten | true: Saunalicht an, false: aus Beispiel: `true` |
| `sauna/cmd/eta_model` | boolean |  | Vorhersage-Modell | true: Heizmodell für die Vorhersage einschalten, false: aus (bleibt nach Neustart erhalten) Beispiel: `true` |
| `sauna/cmd/schedule_enabled` | boolean |  | Zeitstart scharf | true: Zeitstart scharf schalten (einmalig, startet bei bereits laufendem Zeitfenster sofort), false: aus Beispiel: `true` |
| `sauna/cmd/schedule_time` | string |  | Zeitstart Zielzeit | Zielzeit "bereit um" als HH:MM (24 h) Beispiel: `06:30` |
| `sauna/cmd/schedule_program` | string |  | Zeitstart Programm | HOT (Heiß) oder HUMID (Feucht) Beispiel: `HOT` |
| `sauna/cmd/set_remaining_minutes` | number | min | Restzeit setzen | Restzeit des laufenden Programms in Minuten (ganze Zahl, mindestens 1) Beispiel: `30` |
| `sauna/cmd/set_temperature` | number | °C | Temperatur Soll setzen | Zieltemperatur im laufenden Betrieb; Temperatur + Feuchte darf 140 nicht überschreiten (kein automatisches Anpassen) Beispiel: `70` |
| `sauna/cmd/set_humidity` | number | % | Feuchte Soll setzen | Zielfeuchte im laufenden Betrieb; bei Heiß nicht möglich, bei Feucht nicht 0; Temperatur + Feuchte darf 140 nicht überschreiten Beispiel: `40` |
| `sauna/cmd/calibrate_chip_temp` | number | °C | Chip-Temperatur kalibrieren | Tatsächliche Chip-Temperatur in °C (z. B. Raumtemperatur kurz nach dem Start, wenn der ESP lange stromlos war); setzt den Offset des Sensors, bleibt nach Neustart erhalten. Antwort CALIBRATE_CHIP_TEMP:OK oder :INVALID Beispiel: `22.5` |
| `sauna/in/door` | string |  | Türsensor (Eingang) | Türzustand aus ioBroker: closed, open oder unknown (HmIP UNREACH). Bei jeder Änderung und alle 60 s senden; nach 180 s ohne Nachricht gilt die Tür als unbekannt. Retained Nachrichten ignoriert die Firmware Beispiel: `closed` |
<!-- OBJEKTE:ENDE -->

## ioBroker als Broker (mqtt-Adapter, Server-Modus)
Stand: ioBroker.mqtt 8.1.2.

**Einstellungen:** Diese beiden Haken bleiben **aus**:
- „Retain-Flag setzen“
- „Nachrichten ohne "retain"-Flag senden“ (Servereinstellungen)

**Warum:** Der Adapter speichert jeden Wert und sendet ihn bei jedem (Neu-)Verbinden erneut an die Steuerung. Dass es sich um einen alten Wert handelt, erkennt sie nur am Retain-Flag; solche Nachrichten verwirft sie. Ohne das Flag würde sie einen alten `cmd/start_hot` als neuen Befehl ausführen und **den Ofen starten**, und ein alter Türzustand gälte als aktuell.

**Befehle senden:** Mit diesen Einstellungen trägt auch ein normaler Schreibzugriff auf einen Datenpunkt das Retain-Flag und wird verworfen. Befehle (und `in/door`) deshalb aus einem Skript mit `retain: false` senden, z. B. ein Programmstart:

```js
sendTo('mqtt.0', 'sendMessage2Client', { topic: 'sauna/cmd/start_hot', message: 'true', retain: false });
```

**Skript für die Datenpunkte:** [tools/iobroker/sauna-mqtt-objekte.js](../../tools/iobroker/sauna-mqtt-objekte.js) im JavaScript-Adapter anlegen und starten; heißt die MQTT-Instanz nicht `mqtt.0`, `PREFIX` anpassen. Es
- legt fehlende Datenpunkte an und ergänzt Namen, Beschreibungen, Einheiten, Rollen und Wertelisten,
- legt `sauna.reachable` an (boolean, aus `online` abgeleitet; dafür muss das Skript aktiv bleiben),
- richtet für Messwerte und Zustände der Heizkurve die Aufzeichnung in `influxdb.0` ein, sofern es diese Instanz gibt (vorhandene Einstellungen am Datenpunkt bleiben erhalten).

Nach einem Release mit neuen MQTT-Werten die neue Skriptfassung einspielen und einmal starten.

Skript und die Tabelle oben werden aus `tools/iobroker/objekte.json` erzeugt (`node tools/iobroker/gen.mjs`, Prüfung mit `--check`).

## Chip-Temperatur
- Der ESP32 misst seine Chiptemperatur mit dem internen Sensor (`temperatureRead`, 1-s-Takt, Glättung ca. 5 s) und sendet `system/chip_temperature` (höchstens alle 30 s) und `system/chip_overheat` (sofort bei Änderung). Keine Anzeige im UI.
- Betriebssichtbarkeit: `system/reset_reason` (Grund des letzten Neustarts; `TASK_WDT`, `INT_WDT`, `PANIC`, `BROWNOUT` sind Störungen, `POWERON`/`SW` normal), `system/heap_min`, `system/heap_block_min`, `system/stack_min` (Tiefstwerte in Bytes, höchstens alle 60 s, nur bei Änderung; Quellen `esp_get_minimum_free_heap_size`, `diag::uiBlockMinBytes`, `diag::stackFreeMin`). Warnschwellen: Stack unter 1000 B, Heap-Block unter ca. 20 KB. Auch im Produktiv-Env ohne `/log` sichtbar. In der Simulation (`plant sim`) wie alles andere nicht veröffentlicht.
- Überhitzung: Flag ab **70 °C**, zurück unter **65 °C** (`lib/sauna_core/chip_temp.h`). Begründung: Modul bis 85 °C Umgebung spezifiziert, PETG-Gehäuse erweicht ab ca. 80 °C; der Chip liegt im Betrieb schon 10–20 K über der Umgebung.
- Der Sensor des klassischen ESP32 ist grob (Schritte ca. 0,56 K, Abweichung mehrere K). Einmal kalibrieren mit `sauna/cmd/calibrate_chip_temp` = tatsächliche Chiptemperatur in °C: ESP lange stromlos lassen, starten, nach ca. 10 s die Raumtemperatur senden (Chip ist dann noch nahe der Umgebung). Offset steht in NVS (`tofs`), Antwort in `sauna/result` (`CALIBRATE_CHIP_TEMP:OK` oder `:INVALID`). Ohne Kalibrierung gilt der Rückfallwert `CHIP_TEMP_OFFSET_DEFAULT` (−25,5 K, `mqtt_adapter.cpp`); er greift, wenn in NVS kein Offset steht (z. B. nach vollständigem USB-Flash mit gelöschtem NVS). OTA lässt NVS unberührt.
## Türsensor
Der Türsensor hängt nicht an der Firmware: ein externes System (z. B. eine Smart-Home-Zentrale) schreibt `<prefix>/in/door` = `closed`, `open` oder `unknown`, ohne Retain-Flag, bei jeder Änderung und **alle 60 s** als Lebenszeichen.
- **Nach Neustart abholen:** Die Firmware speichert den Türzustand nicht (nach dem Boot gilt er als unbekannt, ioBroker ist die Quelle). Sie abonniert `in/door` vor der Meldung `online`; das Skript sendet den Zustand sofort, wenn `sauna/online` auf `online` springt (Neustart, WLAN-/Broker-Abbruch), statt bis zum nächsten 60-s-Takt zu warten.
- Kommt 180 s nichts (Broker oder Skript ausgefallen) oder steht `unknown`, gilt die Tür als **unbekannt**. Retained Nachrichten werden ignoriert (wie bei Befehlen).
- **Nur Fernstart wird gesperrt** (Quelle MQTT, Web, intern): Tür offen = `START:DOOR_OPEN`, Tür unbekannt = `START:DOOR_UNKNOWN`. Das Display startet immer und zeigt nur an (Info-Zeile "Tür": offen, zu, unbekannt, kein Sensor).
  Gilt nur beim Start; Lüften und laufender Betrieb bleiben unberührt.
- Der Eingang ist nur aktiv, wenn die Firmware mit `DOOR_SENSOR_MQTT=1` gebaut ist (`include/config.h`); sonst gilt "kein Sensor" und keine Türprüfung.
- **Ofen ohne Verdampfer** (`-DHAS_STEAMER=0`): Befehle mit Feuchte (`START` mit `FEUCHT`/Feuchte > 0, `SET_HUMIDITY`, Zeitstart-Programm `HUMID`) antworten mit `VALUE_INVALID`; Feuchte-Topics bleiben, zeigen aber nur Messwerte.
- **Ohne Lüfter** (`-DHAS_FAN=0`): `ventilate_now`, `skip_ventilation` und `cancel_ventilation` antworten mit `VALUE_INVALID`; `output/fan` wird nicht gesendet.
- **Ohne Licht** (`-DHAS_LIGHT=0`): `light` antwortet mit `VALUE_INVALID`; `output/light` wird nicht gesendet.
- **Reed-Türkontakt direkt am ESP (ungetestet):** `-DDOOR_SENSOR_PIN=<GPIO>` (J5: IN1 = 34, IO4, IO13), `DOOR_SENSOR_CLOSED_LEVEL` (Pegel bei geschlossener Tür, Standard 1 für IN1 mit Schließer-Reed gegen GND) und `DOOR_SENSOR_PULLUP=1` für IO4/IO13. Entprellung 100 ms; mit Reed wird `in/door` ignoriert. `safety/door_open` und die Sperren gelten wie beim MQTT-Eingang.

## Simulation (DevTools `plant sim`)
Solange die Steuerung simuliert, veröffentlicht der ESP **nichts vom Zustand** (`status/…`, `timer/…` usw.); das zuletzt veröffentlichte echte bleibt (retained) stehen. Nur Ergebnisse von MQTT-Befehlen (`result`) gehen weiter. Zurück am Bus wird alles neu gesendet. Grund: Ein Sim-Lauf bis „bereit“ würde in angeschlossenen Automationen (Benachrichtigung, Licht) wie ein echter Lauf wirken, weil Subscriber nur auf `status.state = READY` hören. `status/plant = sim` erscheint deshalb nie auf dem Broker.

## Befehle: Regeln
Payload `false`/`0`/`off` bei Auslösern (Typ boolean) wird still ignoriert (ioBroker-Tasten setzen zurück).
`cmd/start_custom` erwartet genau `{"temperature":T,"humidity":F,"minutes":M}`: alle drei Felder Pflicht, keine weiteren, ganze Minuten; `humidity` 0 = nur Ofen (z. B. `{"temperature":60,"humidity":40,"minutes":30}`).
`cmd/set_temperature` und `cmd/set_humidity` ändern je einen Wert, der andere bleibt. Die Summengrenze (Temperatur + Feuchte ≤ 140) gilt weiter und zieht den anderen Wert **nicht** mit:
von 55 °C / 75 % auf 90 °C / 30 % geht nur erst `set_humidity 30`, dann `set_temperature 90` (umgekehrt `VALUE_INVALID`). Bei Heiß ist `set_humidity` nicht möglich, bei Feucht nicht 0.
Antwort auf jeden Befehl: `<prefix>/result` (nicht retained) = `<BEFEHL>:<ERGEBNIS>`, z. B. `START:OK`, `START:DOOR_OPEN`, `SET_TEMPERATURE:VALUE_INVALID`.
Befehle: `START`, `STOP`, `VENTILATE_NOW`, `SKIP_VENTILATION`, `CANCEL_VENTILATION`, `SET_REMAINING_MINUTES`, `SET_TEMPERATURE`, `SET_HUMIDITY`, `WATER_REFILLED`, `SET_ETA_MODEL`, `SET_SCHEDULE_ENABLED`, `SET_SCHEDULE_TIME`, `SET_SCHEDULE_PROGRAM`.
Ergebnisse: `OK`, `WRONG_STATE`, `DOOR_OPEN`, `DOOR_UNKNOWN`, `WATER_EMPTY`, `BUS_FAILED`, `VALUE_INVALID`. Unbekannte/ungültige Topics bzw. Payloads: `<topic>:UNKNOWN|INVALID`; volle Warteschlange: `QUEUE_FULL`.

## Sicherheit (verbindlich)
- **Retained Befehle werden nie ausgeführt** (ein alter Befehl würde sonst bei jeder Verbindung erneut starten). Manche Smart-Home-Adapter senden Schreibzugriffe immer mit RETAIN=1; dann kämen gespeicherte `cmd/*`-Werte beim Verbinden als frische Befehle an, die Firmware ignoriert sie deshalb.
- Befehle laufen durch dieselbe Prüfung wie Display und Web: Tür nur beim Start und nur für Fernstart (offen oder unbekannt abgelehnt, Display ausgenommen), Wasser leer, Grenzen, Summe Temperatur + Feuchte ≤ 140, kein Start bei ausgefallenem Bus. Die UI-Regel
  "anderer Wert wird verringert" gilt **nicht** für MQTT: überschreitende Werte werden abgelehnt (`VALUE_INVALID`), der Absender sieht das in `result`.
- Befehle wirken auf die Sauna nur im Schreibmodus (`status/plant` = `LIVE`). Er ist in der veröffentlichten Fassung aus (`[write_mode]` in `firmware/platformio.ini`, [SAFETY](../../SAFETY.de.md)). Ohne ihn (`OBSERVATION`) folgt die Sauna den Befehlen nicht; die Steuerung rechnet nur mit.
- Zugriff auf den Broker (Benutzer/Passwort, ACL auf `sauna/#`) liegt beim Betreiber; unverschlüsselt im LAN.


## Test mit mosquitto-Clients
```
mosquitto_sub -h <broker> -u <user> -P <pw> -t 'sauna/#' -v
mosquitto_pub -h <broker> -u <user> -P <pw> -t sauna/cmd/start_hot -m true
mosquitto_pub... -t sauna/cmd/start_custom -m '{"temperature":60,"humidity":40,"minutes":30}'
mosquitto_pub... -t sauna/cmd/set_remaining_minutes -m 30
mosquitto_pub... -t sauna/cmd/stop -m true
mosquitto_pub... -t sauna/in/door -m closed     # open | unknown
```
