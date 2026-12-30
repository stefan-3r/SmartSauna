# Sicherheit und Betrieb

Zusammenfassung der verbindlichen Regeln. Maßgeblich ist `SAFETY.md`; hier steht, was im Alltag und bei Störungen zählt, und welcher Test welche Regel absichert.

## 1. Grundsätze

- Die Leistungseinheit (LE) schaltet 400 V und enthält den Übertemperaturschutz. Nicht öffnen, nicht umbauen. Arbeiten nur am Kleinspannungs-Bus.
- Beim Umstecken Hauptschalter aus. Hardwaretests mit Heizung nur beaufsichtigt.
- Die Steuerung ist nie die einzige Sicherheitseinrichtung. Fällt der ESP aus, beendet die LE nach der Restdauer selbst (Totmannfunktion über die Dauer). Bis dahin heizt sie weiter: Funkstille am Bus schaltet nicht ab.
- Der ESP startet immer im Empfangsmodus (Sender aus, DE LOW). Gesendet wird nur über `TxGate`.

## 2. Verhalten im Betrieb
Die Tabelle gilt bei eingeschaltetem Schreibmodus (`[write_mode]` in `firmware/platformio.ini`); in der Standardfassung der veröffentlichten Firmware ist er aus und die Steuerung zeigt nur an.

| Situation | Verhalten |
| --- | --- |
| Boot | Beobachten; Schreibmodus startet selbst, wenn der Bus 6 s ohne fremdes Bedienteil-Telegramm war |
| Fremdes Telegramm (zweiter Sender) | Sitzung endet sofort, Schreibmodus aus, bleibt aus bis Neustart |
| LE antwortet nicht mehr | Anzeige „Störung“, Werte veraltet, Controller greift nicht ein; nach 30 s Wiederanmeldung, Sitzung ruht bis sich das Soll ändert |
| ESP-Neustart bei laufender LE | Programm wird übernommen (Soll von der LE, sonst gespeichert, sonst konservativ aus Ist-Werten); nichts wird abgeschaltet |
| bus-, control- oder ui-Task hängt | Task-Watchdog (5 s; ui-Task, ebenso LVGL-Fehler) startet den ESP neu (Reset-Grund „Task-Watchdog“ im Log); danach wie ESP-Neustart bei laufender LE |
| Wasser leer | Warnung bleibt bis zur Bestätigung; auf den Alarm sendet der ESP nichts; Bestätigung sendet einmal Verdampfer aus, Soll-Feuchte, Soll-Temperatur, Verdampfer ein |
| Tür offen | nur Fernstart (Web, MQTT) wird abgelehnt; Display startet immer; später öffnende Tür ändert nichts |
| Ausschalten | LE-Nachlauf wird sofort mit `8C` beendet; Lüften startet nur gezielt durch den Controller |
| Niemand öffnet die Tür | Im Fenster Start + 10 min bis Bereit + 30 min keine Türöffnung: Abschaltung wie beim normalen Ausschalten (Wartezeit, automatisches Lüften); ohne Türsensor oder bei unbekanntem Zustand entfällt sie; Flag `safety/idle_shutdown`; Tests `test_leerlauf_*` |
| Controller und LE laufen auseinander (Befehl noch nicht umgesetzt) | Der Controller springt sofort in den neuen Zustand, die Anzeige folgt ihm (kein Sperren der Bedienung). Die Statusleiste zeigt ein blinkendes Licht, solange die LE das Soll nicht umgesetzt hat (`PlantStatus.sync`, nur im Schreibmodus mit gültigem Bus). Nach 45 s ohne Wirkung: rotes Dauerlicht. Aus gewinnt: eine begonnene, noch nicht gesendete Startfolge wird verworfen, der Planer zieht Aus nach, sobald das Ofenbit kommt (auch Lüften/Nachlauf per `8C`); MQTT `status/sync`; Tests `test_sync_*` |
| Zeitstart (Zielzeit, einmalig) | Start bei Zielzeit − Heizprognose über den normalen Fernstart (Tür, Bus, Wasser geprüft); jeder abgelehnte Versuch: kein Start, kein Nachholen (Ergebnis `schedule/result`); Startzeit schon vorbei (auch nach Neustart des ESP): sofort starten; Sauna läuft zur Startzeit schon: verfällt (`EXPIRED_STATE`); ohne Uhrzeit: kein Start; Test `test_zeitstart_*` in `test_core` |
| Schreibmodus von Hand beenden | `live aus`, `POST /live` mit Body `aus`, `tx lock` |

## 3. Grenzen

- Soll-Temperatur 40–110 °C, Soll-Feuchte 20–100 %, Dauer 1–240 min (4 h, `Config::REST_MAX_MIN`), Summe Temperatur + Feuchte höchstens 140.
- Je Aktion höchstens 3 Wiederholungen, wenn die LE sie nicht umsetzt; Abschaltbefehle werden unbegrenzt wiederholt.

## 4. Regel → Test

Native Tests: `python3 -I firmware/scripts/fw.py test`.

| Regel | Test (Datei) |
| --- | --- |
| Ohne Freigabe nie senden | `test_ohne_arm_nie_senden` (`test_griffin`), `test_ohne_anforderung_nie_senden` (`test_live`) |
| Aus unmittelbar nach Start oder Lüften: kein Ofen, Anzeige im Soll | `test_sync_aus_waehrend_startfolge_verwirft_rest_und_endet_ohne_ofen`, `test_sync_aus_nachdem_ofen_schon_an_ist_wird_nachgezogen`, `test_sync_lueften_und_abbrechen`, `test_sync_stoerung_wenn_le_nicht_reagiert` (`test_griffin`) |
| Schreibmodus: Freigabe erst bei ruhigem Bus, Ende bei fremdem Sender/Sendefehler/`live aus` nimmt TxGate zurück, Wiederanmeldung nur nach Verbindungsverlust mit Autostart und ruhend | `test_live` (Env `native_tx`, alle 8 Tests) |
| Freigabe nur bei ruhigem Bus | `test_arm_nur_bei_ruhigem_bus` (`test_griffin`) |
| Fremder Sender beendet sofort | `test_fremder_sender_beendet_sofort` (`test_griffin`) |
| Sendefehler beendet die Sitzung | `test_senden_fehler_beendet` (`test_griffin`) |
| Verlorene Sitzung, Wiederanmeldung | `test_sitzung_verloren_wiederanmeldung`, `test_sitzung_endgueltig_verloren` (`test_griffin`) |
| Wiederaufnahme ruht bis zur Änderung | `test_wiederaufnahme_nach_verbindungsverlust_ruht`, `test_ruht_bis_zum_ersten_befehl` (`test_griffin`) |
| Befehle nur in freien Slots | `test_befehle_nur_in_freien_slots` (`test_griffin`) |
| Wertegrenzen | `test_planer_grenzen` (`test_griffin`), `test_summe_temperatur_feuchte_max_140` (`test_core`) |
| Retries begrenzt, Aus unbegrenzt | `test_planer_gibt_nach_retries_auf`, `test_aus_wird_immer_wiederholt` (`test_griffin`) |
| Neustart übernimmt laufende LE | `test_neustart_laufende_le_wird_uebernommen_nicht_abgeschaltet`, `test_neustart_ohne_programmwissen_ist_konservativ` (`test_griffin`) |
| Nachlauf nur gezielt, sonst beenden | `test_nachlauf_beenden_nur_wenn_gewollt`, `test_aus_nach_wartet_beendet_nachlauf_der_le` (`test_griffin`) |
| Wasser leer: Warnung, Quittung | `test_wasser_leer_warnung_bestaetigen_und_neu_starten`, `test_planer_quittiert_wasseralarm_mit_verdampfer_aus` (`test_griffin`), `test_wasser_leer` (`test_core`) |
| Busausfall: nur anzeigen | `test_busausfall_nur_anzeigen_und_weiterlaufen` (`test_core`), `test_plant_status_ungueltig_bei_busausfall_im_schreibmodus` (`test_griffin`) |
| Tür nur beim Fernstart | `test_tuer_display_startet_immer_fernstart_nicht` (`test_core`) |
| `millis`-Überlauf (49,7 Tage) ändert nichts | `test_zeitueberlauf_programm_und_tuer` (`test_core`), `test_zeitueberlauf_saunagang`, `test_zeitueberlauf_neustart_uebernahme` (`test_griffin`) |
| Rahmen, CRC und Schaltbytes wie in echten Mitschnitten | `test_replay` (Fixture aus aufgezeichneten ESP-Logs) |

**Nicht durch automatische Tests abgedeckt:** die Zuordnung „TxGate gesperrt nach Boot“ auf Hardwareebene (DE-Pin LOW) ist nur am Gerät prüfbar.

## 5. Wiederkehrende Abläufe

- **Firmware bauen, testen, aufspielen:** `python3 -I firmware/scripts/fw.py build|test|ota --host <ip-oder-name>`.
- **Zugangsdaten** (WLAN, OTA, MQTT) nur in `firmware/include/secrets.h` (gitignoriert).
- **Web-Zugriff**: Seite, Zustand und Bedienung ohne Anmeldung; wer im Heimnetz ist, kann ohnehin über ioBroker/MQTT bedienen. Fremde Webseiten sperrt die Origin-Prüfung bei POST. OTA (`/update`) und DevTools-Routen bleiben hinter Basic Auth. Voraussetzung: Gastnetz getrennt, kein Zugriff von außen.
- **Bei Auffälligkeit am Ofen:** Hauptschalter aus. Die LE schützt sich selbst; danach, wenn eine DevTools-Fassung läuft, das Log sichern (`tools/wlanlog.py`).

## Kindersicherung
Optionaler Code vor dem Einschalten an Display und Web ([ui.md](ui.md), Abschnitt 12). Reiner Bedienschutz: MQTT, der Hauptschalter und das Ausschalten sind nicht betroffen. Tests: `test_pin_*` in `firmware/test/test_ui`.
