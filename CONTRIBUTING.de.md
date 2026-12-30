# Mitmachen

🇬🇧 [English version](CONTRIBUTING.md)

Pull Requests sind willkommen. Es ist ein Freizeitprojekt: **kein Support, keine Antwortzeit.** Issues und PRs können lange liegen oder unbeantwortet bleiben. Forks sind willkommen (Lizenz: nicht kommerziell).

Bitte lies auch den [Verhaltenskodex](CODE_OF_CONDUCT.de.md).

## Vor dem PR
- Bei allem, was größer als ein Fix ist, zuerst ein Issue eröffnen.
- Bauen und testen: `python3 -I firmware/scripts/fw.py test` (Host-Tests, müssen grün bleiben) und `python3 -I firmware/scripts/fw.py build --env d1mini32_display`. Die CI führt die Tests bei jedem PR aus.
- Neue Protokollerkenntnisse gehören mit Beleg (z. B. kurzer dekodierter Auszug) in `docs/de/protokoll.md`, bevor der Code geändert wird.
- Kleine PRs, ein Thema je PR, keine unbeteiligte Umformatierung. Code-Kommentare sind deutsch, Bezeichner wie im umgebenden Code.
- Alles, was den Schreibweg betrifft (`firmware/lib/sauna_griffin`, `platform/esp32/griffin_tx.*`), braucht einen Test und eine Erklärung, was schiefgehen kann.

## Übersetzungen
Eine neue Sprache für Display und Web-Seite ist eine Datei, `firmware/lang/<code>.txt`; Code muss nicht geändert werden. Ablauf und Regeln (Längengrenzen, darstellbare Zeichen der Display-Schrift): [firmware/lang/README.de.md](firmware/lang/README.de.md). Bitte die Seiten ansehen und im PR sagen, wie du geprüft hast.

Eine übersetzte Readme (`README.<code>.md` im Wurzelordner, oben in `README.md` verlinkt) ist willkommen, aber freiwillig. Maßgeblich bleibt `README.md`; eine weit veraltete Übersetzung kann entfernt werden. Sicherheitstexte (`SAFETY.md`) nur übersetzen, wenn du für den Wortlaut einstehen kannst; sonst auf die englische Fassung verlinken.

## Tests an der Hardware
Der Maintainer hat eine Anlage (Harvia Combi mit Griffin). PRs werden in den Host-Tests und im Simulator geprüft; Änderungen, die den echten Ofen brauchen, testet der Maintainer, wenn die Zeit es zulässt, oder du testest selbst und beschreibst das Ergebnis im PR. Änderungen am Schreibmodus nie an einer Sauna testen, die nicht beaufsichtigt ist.

## Sign-off (DCO)
Füge jedem Commit `Signed-off-by: Dein Name <mail>` hinzu (`git commit -s`). Damit bestätigst du das [Developer Certificate of Origin](https://developercertificate.org/) und dass dein Beitrag unter den Lizenzen dieses Projekts weitergegeben werden darf (Code: PolyForm Noncommercial 1.0.0; Hardware/Doku: CC BY-NC-SA 4.0).

## Probleme melden
Nutze die Issue-Vorlagen. Gib Firmware-Version, Env, einen Logauszug und die Erwartung an. Sicherheitsprobleme: siehe SAFETY.de.md.
