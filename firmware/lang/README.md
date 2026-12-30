# Language files

Display and web page show the texts of one language, chosen when the firmware is built. Only that language ends up in flash. MQTT topics and values, logs and developer pages do not depend on it.

[Deutsch](README.de.md)

## Choosing a language

In `firmware/platformio.ini` set `lang = en` in the section `[sauna_options]`, or set the environment variable `SAUNA_LANG=en` for one build. Included: `de` (default), `en`.

## Adding a language

1. Copy `en.txt` to `<code>.txt`, for example `nl.txt`.
2. Translate the text to the right of each `=`. Keep the keys. The comments explain where a text appears; they can stay as they are.
3. Run `python3 scripts/gen_lang.py --check` in `firmware/`.
4. Build with `SAUNA_LANG=<code>` and look at the screens.

No code changes are needed. Keys you leave out are shown in English, and the build lists them.

## Rules checked by the build

- Length limit per text in UTF-8 bytes (umlauts and accented letters count twice), mostly 15 to 47. The table is at the top of `scripts/gen_lang.py`; the build names the text and its limit.
- Placeholders `%s`, `%u` and `%%` must appear as in `en.txt`, in the same order.
- The characters `< > " \ &` are not allowed.
- The display font contains ASCII, `ÄÖÜäöüß`, `°`, `·` and `…`. Texts shown on the display may only use these; other characters need larger fonts (`lib/sauna_lvgl/fonts`). Texts only on the web page (`web.*`, `a11y.*`) take any character.

The limits fit the memory buffers, not the screen width. A text within the limit can still be too wide, so check the screens.
