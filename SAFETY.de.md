# Sicherheit

🇬🇧 [English version](SAFETY.md)

**Lies das, bevor du etwas aus diesem Repository baust oder benutzt.**

1. **400 V.** Die Leistungseinheit (LE) eines Harvia-Ofens schaltet Netzspannung und enthält den Übertemperaturschutz. Nicht öffnen, nicht verändern. Du arbeitest nur am Kleinspannungs-Stecker des Bedienteils (ca. 13 V), beim Ein- und Ausstecken ist der Hauptschalter aus.
2. **Keine Sicherheitseinrichtung.** Diese Steuerung ist nie der einzige Schutz. Der Begrenzer des Ofens bleibt zuständig. Ein ausgefallener ESP32, WLAN, ein Fehler oder ein falscher Wert können den Ofen eingeschaltet lassen, bis sein eigener Timer abläuft. Eine Sauna nie unbeaufsichtigt betreiben, nichts auf den Ofen legen, den Hauptschalter in Reichweite halten.
3. **Der Schreibmodus ist standardmäßig aus.** Die Standard-Firmware hört nur zu. Damit sie den Ofen starten und stoppen darf, musst du das selbst in `firmware/platformio.ini` (`[write_mode]`) einschalten, auf eigene Gefahr.
4. **Grenzen in der Firmware** (Anlage des Autors): Soll-Temperatur 40–110 °C, Feuchte 20–100 %, Dauer 1–240 min; Aktionen werden höchstens 3-mal wiederholt (Abschaltbefehle unbegrenzt). Jedes fremde Telegramm am Bus beendet die Sitzung sofort. Diese Grenzen sind keine Garantie.
5. **Unbeaufsichtigter Start (Zeitstart, Fernstart per MQTT/Web)** ist eine Funktion, keine Empfehlung. Prüfe, was deine Versicherung und die Anleitung des Ofens dazu sagen. Tür, Wasserstand und Bus werden geprüft, aber nur, wenn die Sensoren funktionieren.
6. **Netzwerk.** Web-Oberfläche und MQTT haben keine Benutzeranmeldung (jeder in deinem LAN kann den Ofen bedienen); OTA-Update und Entwicklerrouten sind passwortgeschützt. Das Gerät nicht ins Internet stellen, ein getrenntes Netz für IoT-Geräte nutzen.
7. **Arbeiten auf der Netzseite** (Netzteil, Verdrahtung) nur durch Fachkräfte.
8. **Keine Gewährleistung, keine Haftung.** Die Lizenzen schließen jede Gewährleistung und Haftung im gesetzlich zulässigen Umfang aus. Für deine Installation bist du verantwortlich.

Details zum Verhalten der Firmware: [docs/de/sicherheit.md](docs/de/sicherheit.md). Sicherheitsprobleme bitte privat über GitHub melden statt als öffentliches Issue: [Schwachstelle melden](https://github.com/stefan-3r/SmartSauna/security/advisories/new) (Reiter Security).
