# Sprachdateien

Display und Web-Seite zeigen die Texte einer Sprache, die beim Bauen der Firmware gewählt wird. Nur diese Sprache landet im Flash. MQTT-Topics und -Werte, Logs und Entwicklerseiten sind davon unabhängig.

[English](README.md)

## Sprache wählen

In `firmware/platformio.ini` im Abschnitt `[sauna_options]` `lang = en` setzen, oder für einen Bau die Umgebungsvariable `SAUNA_LANG=en`. Enthalten: `de` (Standard), `en`.

## Sprache ergänzen

1. `en.txt` nach `<code>.txt` kopieren, z. B. `nl.txt`.
2. Den Text rechts vom `=` übersetzen. Die Schlüssel bleiben. Die Kommentare erklären, wo ein Text erscheint; sie können unverändert stehen bleiben.
3. In `firmware/` `python3 scripts/gen_lang.py --check` ausführen.
4. Mit `SAUNA_LANG=<code>` bauen und die Seiten ansehen.

Code muss nicht geändert werden. Fehlende Schlüssel erscheinen auf Englisch, der Bau nennt sie.

## Regeln, die der Bau prüft

- Höchstlänge je Text in UTF-8-Bytes (Umlaute und Akzentbuchstaben zählen doppelt), meist 15 bis 47. Die Tabelle steht oben in `scripts/gen_lang.py`; der Bau nennt Text und Grenze.
- Die Platzhalter `%s`, `%u` und `%%` stehen wie in `en.txt`, in derselben Reihenfolge.
- Die Zeichen `< > " \ &` sind nicht erlaubt.
- Die Display-Schrift enthält ASCII, `ÄÖÜäöüß`, `°`, `·` und `…`. Texte auf dem Display dürfen nur diese Zeichen nutzen; für weitere braucht es größere Schriften (`lib/sauna_lvgl/fonts`). Texte nur für die Web-Seite (`web.*`, `a11y.*`) nehmen jedes Zeichen.

Die Grenzen passen zu den Speicherpuffern, nicht zur Bildschirmbreite. Ein erlaubter Text kann trotzdem zu breit sein, deshalb die Seiten ansehen.
