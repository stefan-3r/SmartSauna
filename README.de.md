# SmartSauna

🇬🇧 [English version](README.md)

[![CI](https://github.com/stefan-3r/SmartSauna/actions/workflows/ci.yml/badge.svg)](https://github.com/stefan-3r/SmartSauna/actions/workflows/ci.yml) [![Lizenz: PolyForm Noncommercial](https://img.shields.io/badge/Lizenz-PolyForm%20Noncommercial-blue)](LICENSE)

![SmartSauna: das fertige Gerät an der Saunawand](docs/img/social-smartsauna.de.png)
*Das fertige Gerät (3D-Rendering des gedruckten Gehäuses mit der Display-Oberfläche).*

Ein ESP32 ersetzt das Bedienteil („Griffin“) von Harvia-Combi-Saunaöfen. Es könnte auch an Öfen ohne Verdampfer (Nicht-Combi) mit demselben Bedienteil funktionieren; das ist aber ungetestet. Er spricht über den 4-Draht-RS-485-Bus mit der Leistungseinheit des Ofens, zeigt alles auf einem 3,5"-Touchdisplay und bietet eine Web-Oberfläche sowie MQTT für Smart-Home-Systeme. Nur lokal, keine Cloud. Das Busprotokoll wurde per Reverse Engineering ermittelt und ist hier dokumentiert.

**Direkter Ersatz für das Griffin:** Das SmartSauna-Bedienteil hängt genau dort, wo das Griffin hängt (gleiche Maße für die Wandmontage und die Kabeldurchführung), und steckt mit demselben RJ10-Stecker an der Leistungseinheit. Anders als das Griffin kann es per Smart-Home-Anbindung beobachtet und gesteuert werden. Zusätzlich braucht es nur 5 V am Bedienteil.

> **Nicht mit Harvia verbunden.** „Harvia“ und „Griffin“ sind Marken ihrer Inhaber und werden nur genannt, um die Kompatibilität zu beschreiben. Ein Hobbyprojekt, weitergegeben wie es ist.

## Vorteile gegenüber dem Original-Bedienteil
- **Programme auf Tastendruck:** „Heiß“ und „Feucht“ mit gespeicherten Werten für Temperatur, Luftfeuchtigkeit und Laufzeit, frei änderbar; dazu „Frei starten“ für einen einzelnen Gang
- **Zeitstart:** Du gibst an, wann die Sauna bereit sein soll; die Steuerung errechnet den Start aus den gelernten Aufheizzeiten
- **Smart Home:** Beobachten und Steuern per MQTT (z. B. ioBroker), Aufzeichnung der Heizkurve, Benachrichtigung bei „bereit“
- **Bedienung im Browser:** dieselbe Oberfläche auf Handy und Tablet im Heimnetz
- **Sprachen:** Deutsch (Standard) oder Englisch, Wahl beim Bauen (`lang` in `firmware/platformio.ini`); [eigene ergänzen](firmware/lang/README.de.md)
- **Kindersicherung:** 4-stelliger Code vor dem Einschalten, mit Sperre gegen Ausprobieren
- **Übersicht:** Touchdisplay mit Ist-Werten, Restzeit, „bereit ca.“ und Hinweisen (Wasser leer, Tür offen)
- **Lokal und nachvollziehbar:** keine Cloud, Updates über WLAN, Quellcode, Platine und Gehäuse einsehbar

Zum Steuern des Ofens muss der Schreibmodus eingeschaltet sein (siehe unten). Türanzeige und die Funktionen dazu brauchen einen Türsensor.

**Stand:** läuft täglich an der Sauna des Autors (ein Harvia Combi mit Griffin-Bedienteil). Alles andere ist ungetestet. Optionale Teile (Reed-Türkontakt, Ofen ohne Verdampfer) sind als ungetestet gekennzeichnet. Umgesetzt mit Hilfe von Claude Code, siehe [Entstehung](#entstehung).

> ⚠️ **Sicherheit.** Die Leistungseinheit schaltet 400 V und enthält den Übertemperaturschutz. Du arbeitest nur am Kleinspannungs-Stecker des Bedienteils, nie in der Leistungseinheit. Dieses Projekt ist **keine** Sicherheitseinrichtung. Lies vor dem Bau [SAFETY.de.md](SAFETY.de.md). Das Steuern des Ofens (Schreibmodus) ist **standardmäßig aus** und muss bewusst eingeschaltet werden, siehe `[write_mode]` in [firmware/platformio.ini](firmware/platformio.ini).

## Bilder
![Display-Oberfläche](docs/img/ui-display.de.png)
*Display-Oberfläche (aus dem echten Firmware-Code gerendert).*

![Display-Oberfläche ohne Verdampfer](docs/img/ui-display-ohne-verdampfer.de.png)
*Variante für Öfen ohne Verdampfer (`-DHAS_STEAMER=0`).*

<img src="docs/img/platine-v0.6-vorne.png" width="420" alt="SmartSauna-Platine v0.6, Bestückungsseite (KiCad-Rendering)"> <img src="docs/img/platine-v0.6-hinten.png" width="420" alt="SmartSauna-Platine v0.6, Lötseite (KiCad-Rendering)">

*Platine v0.6, 80 × 95 mm, nur Durchsteckbauteile: Bestückungsseite und Lötseite (KiCad-Rendering). **v0.6 ist nicht getestet** (vom Autor nicht gefertigt); getestet sind v0.5 und die Haptik an v0.5 ([Teststand und Änderungen](docs/de/platine.md#revisionen)).*

<img src="docs/img/gehaeuse-front-vorne.png" width="420" alt="Gehäusefront, Außenseite"> <img src="docs/img/gehaeuse-front-hinten.png" width="420" alt="Gehäusefront, Innenseite"> <img src="docs/img/gehaeuse-korpus-aussen.png" width="420" alt="Gehäusekorpus, Außenseite"> <img src="docs/img/gehaeuse-korpus-innen.png" width="420" alt="Gehäusekorpus, Innenseite">

*Die beiden gedruckten Teile: Front (von vorn und von hinten) und Korpus (von außen und von innen).*

## Was du brauchst
- Einen Harvia-Combi-Ofen mit Griffin-Bedienteil (4-adriger Bus mit Modularstecker); du musst das Bedienteil abziehen können
- Die Platine aus [hardware/schaltplan/pcb](hardware/schaltplan/pcb) (KiCad), rund 25 Durchsteckbauteile, D1 mini32, Waveshare 3,5"-RPi-LCD (F), 5-V-Hutschienennetzteil (HDR-15-5)
- Gedrucktes Gehäuse ([hardware/gehaeuse](hardware/gehaeuse))

Schritt für Schritt: **[docs/de/bauanleitung.md](docs/de/bauanleitung.md)**. Weiter: [Überblick](docs/de/uebersicht.md), [Busprotokoll](docs/de/protokoll.md), [MQTT](docs/de/mqtt.md), [Architektur](docs/de/architektur.md), [Platine](docs/de/platine.md), [Gehäuse](docs/de/gehaeuse.md), [Oberfläche](docs/de/ui.md), [Sicherheit im Detail](docs/de/sicherheit.md).

## Schnellstart (Firmware)
```
cp firmware/include/secrets.example.h firmware/include/secrets.h     # WLAN, OTA-Passwort, optional MQTT eintragen
python3 -I firmware/scripts/fw.py test                               # Host-Tests
python3 -I firmware/scripts/fw.py build --env d1mini32_display       # bauen
python3 -I firmware/scripts/fw.py usb --env d1mini32_display         # erster Flash per USB, danach OTA
```
Optionen (Build-Flags unter `[sauna_options]` in [firmware/platformio.ini](firmware/platformio.ini), siehe [firmware/include/config.h](firmware/include/config.h)): Reed-Türkontakt (ungetestet), NTP-Server, WLAN/MQTT in `secrets.h`. Öfen ohne Verdampfer: `-DHAS_STEAMER=0` (ein Programm „Start“, keine Feuchte; in Host-Tests und Simulator geprüft, nicht an einem echten Ofen). Es gibt keine fertigen Binaries (WLAN- und OTA-Passwort sind einkompiliert); du baust selbst mit PlatformIO.

Ohne Lüfter oder Licht: `-DHAS_FAN=0`, `-DHAS_LIGHT=0` (gleicher Prüfstand).

## Mitmachen, Support, Platinen
Pull Requests sind willkommen, siehe [CONTRIBUTING.de.md](CONTRIBUTING.de.md). Es ist ein Freizeitprojekt: **kein Support, keine Antwortzeit.** Issues dürfen unbeantwortet bleiben.
Zwei übrige unbestückte Platinen (Kupfer wie v0.5.1) biete ich privat im [Marktplatz des ioBroker-Forums](https://forum.iobroker.net/topic/86134/biete-platinen-f%C3%BCr-smartsauna-f%C3%BCr-harvia) an; Kontakt dort per Forum-Chat. Bitte keine Adresse in öffentlichen Threads posten.

## Entstehung
Das Projekt wurde mit Hilfe von [Claude Code](https://claude.com/claude-code) (einem KI-Programmierassistenten von Anthropic) umgesetzt: Firmware, Werkzeuge, Dokumentation und der Platinen-Generator sind gemeinsam damit entstanden. Der Autor gibt die Richtung vor, prüft die Ergebnisse und testet sie am echten Ofen.

## Lizenz
Code: [PolyForm Noncommercial 1.0.0](LICENSE). Hardware, Dokumentation, 3D-Modelle: [CC BY-NC-SA 4.0](LICENSE-HARDWARE-DOCS). Nur nicht kommerzielle Nutzung; bitte „Stefan3R / SmartSauna“ nennen. Hinweis: Die Lizenzen schließen kommerzielle Nutzung aus; das Projekt ist daher quelloffen einsehbar (source-available), aber nicht „Open Source“ im Sinne der Open-Source-Definition. Fremdkomponenten: [NOTICE](NOTICE).
