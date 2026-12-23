# Architektur der Saunasteuerung (Firmware)

Ist-Stand der Firmware in `firmware/`. UI-Verhalten: `docs/de/ui.md`, Bus: `docs/de/protokoll.md`, MQTT: `docs/de/mqtt.md`, Sicherheit: `docs/de/sicherheit.md`.

## 1. Festlegungen

- **Stack:** LVGL als UI-Basis (9.2), klassischer ESP32 ohne PSRAM als Budget-Ziel (Architektur chipunabhängig), Arduino unter PlatformIO (ESP-IDF-Aufrufe nur in Adaptern), Web-UI teilt mit dem Display nur Design-Tokens und Snapshot-JSON.
- **Busausfall im Betrieb:** nur anzeigen (Störung, Werte veraltet), die Steuerung greift nicht ein; das Programm läuft nach Wiederkehr der Verbindung weiter. Schreibmodus: `PlantStatus.valid = false`, nach 30 s Wiederanmeldung (nur Autostart), Planer schaltet den Ofen nie von selbst wieder ein (`docs/de/sicherheit.md`).
- **Tür:** Der Türsensor kommt per MQTT von ioBroker (`in/door`), nicht direkt vom Sensor. Nur **Fernstart** (MQTT, Web-UI, intern) wird bei offener Tür (`TUER_OFFEN`) oder unbekanntem Zustand (`TUER_UNBEKANNT`: Sensor nicht erreichbar oder 180 s keine Meldung) abgelehnt; das Display startet immer und zeigt nur an. Öffnet sich die Tür später, läuft die Sauna weiter.
- **Wasser leer:** Die LE schaltet die Verdampferheizung selbst ab und meldet den Alarm in `64` Byte 3 (Bit 0x20); Feuchtsauna ist bei gesetztem Flag nicht wählbar, Anzeige mit eigenem Symbol. Quittierung und Ablauf: `docs/de/protokoll.md`.
- **DevMode ohne Display:** `d1mini32_dev` muss ohne Display laufen. Das Display ist nur ein weiteres Frontend; ein fehlendes oder defektes Display darf nichts blockieren.
- **Controller-Verhalten:** Start bei ausgefallenem Bus wird abgelehnt (`BUS_AUSGEFALLEN`); Restzeit führt der Controller mit eigenem Timer (läuft bei Busausfall weiter); Neustart: Controller übernimmt ein laufendes Programm der LE (`adopt`, §8); `AUS` in AUS/WARTET ist ein Nullbefehl, in LÜFTEN wirkt es wie Abbrechen; manuelles Lüften (`JETZT_LUEFTEN`) auch aus AUS ohne Türprüfung; kein Rückweg BETRIEBSBEREIT → AUFHEIZEN; Merker „ungelüftet“ bleibt bei neuem Programm und wird nur bei Änderung im NVS gespeichert. Grenzen in `Config`: Heiß 90 °C, Feucht 55 °C/75 % als Standard, Temperatur + Feuchte ≤ 140 bei Feuchtbetrieb (`tPlusHMax`, alle Quellen, `WERT_UNZULAESSIG`; Display/Web verringern den anderen Wert per `applySumLimit`, MQTT lehnt ab); Ist-Feuchte NaN gilt bei Feucht als Ziel nicht erreicht.

## 2. Regeln

1. Abhängigkeiten zeigen nur nach innen. Der Kern (Protokoll, Zustandsautomat, Fehler, ViewModel) ist reines C++ ohne Arduino, LVGL, FreeRTOS und wird im `native`-Env auf dem PC gebaut; das erzwingt die Regel.
2. Jeder Baustein hängt an einem schmalen Vertrag (Port) und ist austauschbar, solange der Vertrag hält.
3. Die Regelung läuft unabhängig von UI und WLAN: Display oder Netz dürfen Bus und Zustandsautomat nie blockieren.

## 3. Schichten

```
 Frontends (gleichrangig: senden Cmd, lesen Snapshot)
 ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌─────────────────┐
 │ Display  │ │ MQTT     │ │ Web-UI   │ │ DevTools (Web)  │
 │ LVGL     │ │ ioBroker │ │ Sauna-   │ │ Analyse, Senden │
 │          │ │          │ │ Seite    │ │                 │
 └────┬─────┘ └────┬─────┘ └────┬─────┘ └───┬─────────────┘
      │ Cmd↓  Snapshot↑          │           │ Roh-Tap, TxGate
 ═════╧════════════╧════════════╧═══ API: Cmd / SaunaSnapshot ══
 ┌────────────────────────────────────────────────────────────┐
 │ KERN (pur, host-testbar)                                   │
 │  SaunaController (Zustandsautomat, Timer, Merker, Startprüfung, Heizmodell) │
 │  ViewModel-Builder (Snapshot → Anzeigetexte/Symbole)       │
 └───────┬───────────────────────────────┬────────────────────┘
 ══════ Port IPlant ═══════════   ══ Port ISensors (Tür,...) ══
 ┌───────────────────────────────┐
 │ PROTOKOLL (pur)               │
 │ Frame-Codec, CRC, Werte       │
 │ GriffinPlant → GriffinDriver  │
 └───────┬───────────────────────┘
 ══════ Port IBusPort + TxGate ═══
   ESP32-UART-Adapter · SimPlant (PC)
```
Weitere Ports: `IDisplay`/`ITouch`/`IBacklight` (LVGL-Treiber), `IStorage` (NVS).

## 4. Verträge

- **`IPlant`** (Leistungseinheit): liefert `PlantStatus` (Ist/Soll, Flags inkl. Wasser leer, Alter der Daten, Gültigkeit), nimmt `PlantCommand` (Modus, Ziele, Zeit, Lüfter, Aus). Implementierungen: `GriffinPlant` (Bus; `command` reicht das Soll an den Schreibweg, §8) und `SimPlant` (Heizmodell, Simulator; `platform/sim/sim_plant.h`).
- **`ISensors`**: Eingänge, die nicht vom Bus kommen (Tür). Ohne Sensor entfällt die Türprüfung.
- **Protokoll in zwei Stufen:** unten Bytes → Telegramme samt CRC (gesichert), oben Telegramme → Werte. Die Bibliothek wird gegen echte Mitschnitte in wahrer Rahmung getestet (`test/test_proto`).
- **`Cmd` (rein) und `SaunaSnapshot` (raus):** `Cmd` ist ein POD mit Quelle (Touch, MQTT, Web), Transport per FreeRTOS-Queue. Der Kern beantwortet jeden Befehl mit einem `CmdResult` (angenommen oder abgelehnt mit Grund, z. B. `TUER_OFFEN`, `WASSER_LEER`). `SaunaSnapshot` ist unveränderlich mit Sequenznummer, per Spinlock-Kopie lesbar.
- **Startprüfung im Kern, nicht im Frontend:** Alle Quellen laufen durch dieselbe Prüfung im `SaunaController` (Tür, Wasser bei Feucht, Plausibilitätsgrenzen).
- **Zwei getrennte Automaten:** Betriebsautomat (AUS … LÜFTEN_NACHHEIZEN) im Kern; UI-Navigation (Einstellungen, Wertdialoge, Schlafmodus, Statusleiste) im `UiController`.
- **Display/Touch:** LVGL ist die Grenze; Treiber (ST7796S, GT911) bestehen nur aus `flush_cb`, `read_cb`, `setBacklight`. Die weckende Berührung (Schlafmodus) wird im Input-Wrapper (`touchRead` in `lvgl_ui.cpp`) bis zum Loslassen verschluckt; ob gesperrt ist, entscheidet allein `UiController::tastenGesperrt`.
- **LVGL und Heap:** LVGL holt Zeichenaufgaben und Zwischenebenen vom gemeinsamen Heap. Keine Objekt-Deckkraft (`lv_obj_set_style_opa`), keine Transformation: beides zeichnet über eine Zwischenebene (bis `LV_DRAW_LAYER_SIMPLE_BUF_SIZE` = 8 KB am Stück). Abblenden nur über `abblenden` in `ui_view.cpp` (Deckkraft je Text/Symbol/Hintergrund). Ein LVGL-Assert (z. B. kein Speicher) schreibt eine Logzeile und startet neu (`lvglAssertFailed`), statt den ui-Task anzuhalten. Größter Heap-Verbraucher war der Log-Abruf `/log` (String bis 6 KB, beim Senden kopiert): jetzt zeilenweise (chunked), Log-Ring 32 Zeilen, Klartext-Antworten nur bei Änderung; der Zeichenpuffer bleibt bei 20 Zeilen (Nutzer: flottes Display geht vor). Touch-Diagnose: je Tipp `touch: x,y Dauer ziel=Druck/Loslassen klick=ja|NEIN neuaufbau=n`.
- **Startseite nachführen statt neu aufbauen:** `UiView::update` vergleicht das Modell ohne die laufenden Werte (Ist-Werte, Restzeit, „bereit ca.“, Balken, Heizsymbole, Countdown der Wartephase; nicht angezeigte Felder wie `backlight`, `fertigIn`). Sind nur diese geändert, setzt `nachfuehren` Text, Balken und Symbol der in `dyn_` gemerkten Objekte; sonst (Zustand, Seite, Status, Hinweise, Schriftwechsel bei dreistelligen Zahlen) baut die Seite neu auf. Zähler `ui_neuaufbau`/`ui_nachgefuehrt` in `/state`. Neue laufende Anzeigen auf der Startseite gehören in `ohneLaufende` und `nachfuehren`, sonst bleiben sie stehen.
- **Bus-Empfang:** `UartBusPort` liest nur UART-Ereignisse und Bytes; das Zusammensetzen zu Telegrammen (Pause > `GAP_TELEGRAM_US`, Überlauf verwirft den Lauf, eigene Sendung als Seite a) macht `RunAssembler` (`lib/sauna_proto/run_assembler.*`, rein). `test_run_assembler` prüft die Fälle, `test_replay` speist alle Telegramme der Mitschnitte (rund 4500) durch ihn und vergleicht CRC, Code und eigene Sendung.
- **JSON ohne `String`:** `/state`, `/ui` und `/werte` schreiben über `JsonWriter` (`lib/sauna_proto/json_writer.h`) in einen festen 1,5-KB-Puffer des net-Tasks (`net.cpp`, `sendJson`) und senden mit `Content-Length` in einem Zug; nur bei Übergröße chunked. Die Erzeuger (`stateFields`, `uiFields`, `valuesFields`) liegen als reine Bibliothek in `lib/` und sind in `test/test_json` getestet (JSON-Syntaxprüfer). Neue Felder dort ergänzen, nie wieder `String` zusammensetzen; chunked mit kleinen Schreibvorgängen kostete 100-200 ms je Abruf. Messung: Dauerabruf von `/ui` (159 Abrufe) lässt den kleinsten freien Heap beim Zeichnen bei 42 KB (Block 39 KB), vorher mit Strings 20 KB (Block 11 KB). Das Log (`/log`) kommt zeilenweise aus dem Byte-Ring der Console.
- **UI als Presenter:** Der Kern berechnet das ViewModel, die LVGL-Views rendern es nur. Das ViewModel ist ohne Display testbar.
- **DevTools** sind Passivbeobachter am Roh-Telegrammstrom und an `TxGate`; die Steuerung kennt sie nicht. Abschaltbar per `FEATURE_DEVTOOLS`.
- **`TxGate`** ist der einzige Weg zum Bus: beim Start gesperrt (DE LOW), nur bewusst entsperrt (Build-Flag plus Laufzeitfreigabe) (`SAFETY.md`, Sicherheit).

## 5. Fehlerverhalten

| Ereignis | Verhalten |
| --- | --- |
| Bus weg im Betrieb | nur anzeigen: Störung (rote Leiste), Werte veraltet, kein Eingriff; Controller behält Zustand und Timer |
| Bus wieder da | Programm läuft weiter; Controller gleicht mit dem `PlantStatus` ab und meldet Abweichungen als Hinweis |
| Tür offen beim Start | Fernstart abgelehnt (`TUER_OFFEN`), Display startet und zeigt nur an |
| Türsensor unbekannt | Fernstart abgelehnt (`TUER_UNBEKANNT`), Info-Seite zeigt „unbekannt“ |
| Tür geht später auf | keine Reaktion außer optionalem Hinweis |
| Wasser leer | Feuchtsauna nicht wählbar (`WASSER_LEER`), Warnung mit Symbol; die LE schaltet die Verdampferheizung selbst ab |

Die LE behält ihren Übertemperaturschutz; die eigene Steuerung ist nie die einzige Sicherheitseinrichtung.

## 6. Tasks (`src/main.cpp`)

| Task | Kern | Priorität | Aufgabe |
| --- | --- | --- | --- |
| bus | 1 | 5 | UART-Ereignisse, Telegramme, TX-Zeitplan (1-ms-Takt) |
| control | 1 | 3 | 10 Hz: Zustandsautomat, Snapshot (`ControlRunner`, Queue 8, Spinlock-Kopie); 6 KB Stack |
| ui | 1 | 1 | `lv_timer_handler` (nur hier LVGL), 20 Hz `UiRunner` |
| net | 0 | 1 | WLAN, MQTT (eigener esp-mqtt-Task), HTTP, OTA, DevTools, SNTP; 10 KB Stack |

bus und control sind beim Task-Watchdog angemeldet (5 s, Neustart). Messwerte unter `GET /state` → `diag`: freier Stack je Task, Warte- und Arbeitszeit des Bus-Tasks (max. seit Start und der letzten 60 s), UART-Rahmenfehler, BREAKs und Überläufe, `ui_schritt`/`ui_runden` (letzter Schritt und Schleifenzähler des ui-Tasks: bleibt der Zähler stehen, zeigt der Schritt die Stelle). Abstürze landen als Core-Dump im Flash (Partition `coredump`); `coredump` (DevTools) gibt Task, PC und Backtrace aus, auflösen mit `xtensa-esp32-elf-addr2line -pfiaC -e firmware.elf <Adressen>` und dem ELF genau dieses Builds.

Austausch zwischen Tasks nur über Queue und Snapshot, keine geteilten Globals. RAM: LVGL mit Teilpuffer, statische Objekte, keine `String`-Objekte im Regelpfad. Flash: Schriften als Teilmenge, Web-UI im Flash, zwei OTA-Slots à 1,875 MB (`firmware/partitions.csv`; OTA schreibt keine Partitionstabelle, sie wurde einmalig per USB aufgespielt, `fw.py ota` bricht bei Images über dem Slot ab). Persistenz (NVS, alle Schlüssel in `platform/esp32/nvs_keys.h`): Merker „ungelüftet“, Programmwerte (`Config`, Blob mit Kennung), Programm `prog` für `adopt`, Heizmodell-Schalter, Anzeige-Einstellungen, Offset der Chip-Temperatur; nur bei Änderung.

## 7. Verzeichnisse und Envs

```
firmware/
  lib/sauna_proto/    Frame-Codec, CRC, wahre Rahmung, Werte, TxGate, IBusPort, RunAssembler (Bytes -> Telegramme), JsonWriter, LineRing   (pur)
  lib/sauna_griffin/  GriffinLink (Sitzung, 12-Slot-Raster), GriffinPlanner (Soll→Folgen), GriffinDriver (Freigabe-Logik), LiveSession (Schreibmodus), GriffinPlant
  lib/sauna_core/     Controller, ViewModel, Typen/Ports, Heizmodell (eta.h), Summenregel, Tür-Eingang (pur)
  lib/sauna_ui/       UiController, UiModel, Theme, Ports
  lib/sauna_lvgl/     LVGL-Views, Schriften, Icons (nur Env d1mini32_display*)
  lib/sauna_mqtt/     Topics, Befehls-Parser, StatePublisher (rein)
  platform/esp32/     bus_uart, griffin_tx, display_st7796, touch_gt911, nvs, mqtt_adapter, net, control_runner, ui_runner, *_json, webui_sauna.h
  platform/sim/       SimPlant, SimSensors, MemStorage
  devtools/           Konsole, Analyzer-Routen, tx_replay, adc_probe
  src/main.cpp        nur Verdrahtung und Tasks
  test/               native Unity-Tests (core, griffin, mqtt, proto, ui, chip_temp)
```

| Env | Zweck |
|---|---|
| `d1mini32` | Betrieb: Bedien-UI (Web), ohne DevTools; Schreibmodus nur mit `firmware/write_mode.ini` |
| `d1mini32_display` | wie `d1mini32` plus Display (LVGL, ST7796S, GT911) |
| `d1mini32_dev_ui` | Analyse + Bedien-UI ohne Display |
| `d1mini32_dev`, `d1mini32_adc` | Analyse (DevTools, `/analyse`, `/log`, `/cmd`), **sendet nie**; `_adc` mit ADC-Pegelmessung |
| `d1mini32_display_dev` | Display + UI + DevTools (Analyse-Konsole, Log, `/cmd`) |
| `native`, `ota` | Host-Tests (`fw.py test`), ArduinoOTA-Vorlage (`fw.py ota` nutzt HTTP-OTA) |

Schalter in `include/config.h`: `FEATURE_DEVTOOLS`, `FEATURE_UI`, `FEATURE_DISPLAY`, `FEATURE_LIVE`, `FEATURE_LIVE_AUTOSTART`, `FEATURE_ADC`. Für reine Analyse `d1mini32_dev`, im Normalbetrieb `d1mini32` bzw. `d1mini32_display` (`--env` wählt). LVGL-Build: `scripts/lvgl_skip_asm.py` überspringt die ARM-Assembler-Dateien von LVGL.

**DevMode-Befehle** (nur DevTools-Envs; Serial oder `POST /cmd` mit `Content-Type: text/plain`, Admin): `ctl start heiss|feucht`, `ctl start frei <T> <F> <min>`, `ctl aus|lueften|skip|abbrechen|status`, `ctl rest <min>`, `ctl ziele <T> <F>`, `ctl modell an|aus`, `ctl gang 1|2` (Gang-Hervorhebung), `ctl eta` / `ctl eta reset heiss|feucht|alle` (gelernte Aufheizzeiten); `plant bus|sim`, in Sim `sim door|water|bus|speed|reset`; `ui show|touch|heiss|…` löst die Ereignisse des Displays aus und gibt den Bildschirm als Text aus; `live an|aus|status`; `coredump` (letzter Absturz); `tx …` (Test-Envs). Auf der echten Anlage läuft immer Echtzeit. Die Simulation speichert nichts vom Controller-Zustand (Merker, Gang, gelernte Zeiten, Programm, Zeitstart): der Controller speichert über `GuardedStorage` (`lib/sauna_core/guarded_storage.h`, Dekorator, nativ getestet), den `ControlRunner` bei `plant sim` sperrt; Einstellungen (Programmwerte, Heizmodell) bleiben schreibbar. Beim Wechsel Sim/Bus lädt der Controller das Gespeicherte neu (`ladeGespeichertes`). Neue Zustandsdaten im `IStorage` gehören in die Sperrliste des Dekorators.

## 8. Schreibmodus (`GriffinPlant`)
`GriffinPlant.command` reicht das Soll des Controllers an `ILinkSink`; `GriffinLink` hält die Sitzung (Anmeldung, 12-Slot-Raster, Antwortüberwachung, Wiederanmeldung), `GriffinPlanner` gleicht Soll und Schaltbyte ab und erzeugt die Befehlsfolgen, `GriffinDriver` bündelt die Freigabe-Logik (Bus ≥ 6 s ohne Bedienteil-Telegramm; fremder Sender beendet die Sitzung sofort; ruht, bis sich das Soll ändert). `LiveSession` (`lib/sauna_griffin/live_session.*`, rein, Tests in `test/test_live` im Env `native_tx`) ist der Zustandsautomat des Schreibmodus (aus → wartet → aktiv, Stoppgründe, Wiederanmeldung nach 30 s nur mit Autostart) und sendet über `TxGate`; `platform/esp32/griffin_tx.*` ist nur der Adapter im Bus-Task (Übergabe zwischen Tasks, Log). **Neustart bei laufender LE:** `SaunaController::adopt` übernimmt das Programm (Quellen in dieser Reihenfolge: Abfragen `29/53/23/51`, gesehener Befehl, NVS `prog`, konservativ aus Ist-Werten); nichts wird abgeschaltet. Regeln und Limits: `SAFETY.md` (Sicherheit), `docs/de/sicherheit.md`.

## 9. MQTT und Web-UI
- **MQTT** (`lib/sauna_mqtt`, `platform/esp32/mqtt_adapter.*`): esp-mqtt im eigenen Task, blockiert Bus und Control nie; Befehle gehen per `ControlRunner::post` in den control-Task, Ergebnisse kommen per `popResult` nach `<prefix>/result`; retained Befehle werden verworfen; ohne `MQTT_HOST` in `secrets.h` aus. Vertrag: `docs/de/mqtt.md`.
- **Web-UI** (`webui_sauna.h`): `GET /` Sauna-Seite (Hochformat 320×480), `GET /ui` liefert das `UiModel` als JSON, `POST /ui/event` löst Ereignisse aus. Die Seite zeichnet nur (`render(model)` ist rein), die Logik liegt im Kern. Eigene `UiRunner`-Instanz (Quelle `WEB`, eigene Navigation, kein Schlafmodus; Konfiguration wird mit der Display-Instanz synchronisiert). Zugriff: ohne Anmeldung offen; die Verteidigung ist die Netzumgebung (getrenntes IoT-Netz, kein Zugriff von außen). Fremde Webseiten sperrt die Origin-Prüfung bei POST (403). Geschützt bleiben OTA und die DevTools-Routen (Basic Auth, Benutzer `sauna`). Die Analyzer-Seite gibt es nur in DevTools-Envs, die Sauna-Seite nur mit `FEATURE_UI`. Tests: `tools/uitest/` (`node --test`, Playwright-Mock, `preview.mjs`).

## 10. Heizmodell und Vorhersage „bereit ca.“
- **Wo:** `lib/sauna_core/eta.h` (`HeizModell`, `HeizSim`, `heizPrognose`), eingebunden in `controller.cpp`; native Tests `test_modell_*`.
- **Modell:** Temperatur über zwei Verzögerungsglieder (Steine, Luft/Fühler) mit Deckel beim Soll. Der Verdampfer wirkt in zwei Phasen: Bis zum Sieden (`tSiede`) heizt der Ofen nur mit dem Anteil `ofenVorSieden`, die relative Feuchte bleibt beim Aufheizen gleich; danach liefert der Dampf zusätzliche Wärme (`qDampf`), und der absolute Dampfdruck steigt mit der Verdampferleistung (`rDampf`). Bereit ist Feucht, wenn der Dampfdruck reicht, den die Soll-Feuchte bei der real erreichten Temperatur verlangt (`hSoll · Magnus(tSoll + tUeber)`). Den Siedebeginn erkennt der Beobachter am Anstieg der relativen Feuchte; ab dann entfällt die Siedezeit. Davor zählt die bisherige Laufzeit des Verdampfers, und solange nichts zu sehen ist, rechnet er mit mindestens 60 s Rest (ohne Anstieg gilt das Wasser nach der 1,5-fachen Siedezeit als heiß). Bei einem Neustart innerhalb von 10 min nach dem letzten Dampf gilt das Wasser als noch siedend. Eingänge sind die **Schaltbits** von Ofen und Verdampfer. Ein Beobachter führt Temperatur und Dampfdruck zur Messung nach, ein Tempofaktor `gT` korrigiert die Temperaturgeschwindigkeit.
- **Parameter:** Die Ofenwerte sind an einen gemessenen Heißlauf angepasst (18 → 90 °C, bereit nach 57 min) und gelten für Heiß und Feucht; die Verdampferwerte an einen gemessenen Feuchtlauf (18 °C / 35 % → 55 °C / 75 %, bereit nach 34 min; das Modell sagt beim Start knapp 34 min voraus). Wer andere Öfen oder Wassermengen hat, passt `HeizModell` an.
- **Schalter:** `modellAktiv_` (NVS `etamod`, Standard **aus**) per `ctl modell an|aus`, `POST /modell` (Admin) oder MQTT `sauna/cmd/eta_model`. Ohne Schalter gilt die lernende Schätzung `EtaModel`. Die Prognose ändert nie die Regelung; sie erscheint nur bei aktivem, gültigem Modell auf der Restzeitkarte (`ViewModel.etaAnzeige`, „bereit ca. hh:mm Uhr“, Balken `balkenZeit`).
- **Uhrzeit:** SNTP (`configTzTime`, CET/CEST) in `net.cpp`; die Tageszeit wird nur im net-Task berechnet und zwischengespeichert (`netTagSek`), weil `localtime_r` im 4-KB-Stack des control-Tasks die vermutete Ursache für Abstürze war.
- **MQTT:** `status/eta_model`, `status/ready_at`, `timer/eta_minutes`.

