# Erzeugt lang_gen.h aus lang/<code>.txt. PlatformIO-pre-Skript oder Aufruf: python3 gen_lang.py --check | <code> <Ausgabeordner>
import json, os, re, sys

# Puffergrößen der UI-Strukturen (ui_types.h): höchste Länge in UTF-8-Bytes je Schlüsselgruppe
LIMITS = {"title": 23, "item": 19, "name": 15, "val": 15, "msg": 39, "pin": 15, "view": 47, "web": 120}
# einzelne Schlüssel, die in engere Puffer oder Flächen passen müssen
KEY_LIMITS = {"view.next": 10}
FORBIDDEN = '<>"\\&'   # Texte landen in C-Literalen und in HTML
REFERENCE = "en"


class LangError(Exception):
    pass


def parse(path):
    out = {}
    with open(path, encoding="utf-8-sig") as f:
        for no, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            key, sep, text = line.partition("=")
            key, text = key.strip(), text.strip()
            if not sep or not text:
                raise LangError("%s:%d: erwartet 'key = text'" % (path, no))
            if key in out:
                raise LangError("%s:%d: Schlüssel %s doppelt" % (path, no, key))
            out[key] = text
    return out


def display_charset(firmware):
    with open(os.path.join(firmware, "lib", "sauna_lvgl", "fonts", "sauna_text_16.c"), encoding="utf-8") as f:
        ranges = re.search(r"-r (\S+)", f.read(2000)).group(1)
    chars = set()
    for part in ranges.split(","):
        a, _, b = part.partition("-")
        chars.update(map(chr, range(int(a, 16), int(b or a, 16) + 1)))
    return chars


def placeholders(text):
    found = re.findall(r"%[su%]", text)
    if len(found) != len(re.findall(r"%%|%", text)):
        return None
    return [p for p in found if p != "%%"]


def load(firmware, code):
    """Texte der Sprache, fehlende Schlüssel aus der Referenz. Rückgabe: (texte, fehlende Schlüssel)."""
    lang = os.path.join(firmware, "lang")
    ref = parse(os.path.join(lang, REFERENCE + ".txt"))
    path = os.path.join(lang, code + ".txt")
    if not re.fullmatch(r"[A-Za-z0-9_-]+", code) or not os.path.isfile(path):
        raise LangError("Sprache '%s' nicht gefunden (lang/%s.txt)" % (code, code))
    own = parse(path)
    charset = display_charset(firmware)
    errors = ["unbekannter Schlüssel %s" % k for k in own if k not in ref]
    for key, text in own.items():
        if key not in ref:
            continue
        group = key.split(".")[0]
        limit = KEY_LIMITS.get(key, LIMITS[group])
        size = len(text.encode("utf-8"))
        if size > limit:
            errors.append("%s: %d Bytes, erlaubt %d" % (key, size, limit))
        bad = sorted(set(text) & set(FORBIDDEN)) + sorted(c for c in set(text) if ord(c) < 32)
        if bad:
            errors.append("%s: nicht erlaubte Zeichen %r" % (key, "".join(bad)))
        missing = sorted(set(text) - charset) if group != "web" else []
        if missing:
            errors.append("%s: Zeichen fehlen in der Display-Schrift: %s" % (key, "".join(missing)))
        want = placeholders(ref[key])
        if want and placeholders(text) != want:
            errors.append("%s: Platzhalter müssen %s sein (gleiche Reihenfolge, %% als %%%%)" % (key, " ".join(want)))
        elif not want and "view." in key and placeholders(text) != []:
            errors.append("%s: hier ist kein Platzhalter erlaubt" % key)
    if errors:
        raise LangError("lang/%s.txt:\n  " % code + "\n  ".join(errors))
    return {k: own.get(k, v) for k, v in ref.items()}, [k for k in ref if k not in own]


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def header(texts, code):
    lines = ["#pragma once", "// GENERIERT von scripts/gen_lang.py aus lang/%s.txt" % code]
    lines += ["#define TR_%s %s" % (k.replace(".", "_").upper(), c_string(v)) for k, v in texts.items()]
    js = "const T=" + json.dumps(texts, ensure_ascii=False, separators=(",", ":")) + ";"
    lines.append("#define TR_WEB_JS %s" % c_string(js))
    return "\n".join(lines) + "\n"


def write(firmware, code, out_dir):
    texts, missing = load(firmware, code)
    if missing:
        print("gen_lang: lang/%s.txt: %d Texte fehlen, nehme Englisch: %s" % (code, len(missing), ", ".join(missing)))
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "lang_gen.h")
    new = header(texts, code)
    try:
        with open(path, encoding="utf-8") as f:
            if f.read() == new:
                return
    except OSError:
        pass
    with open(path, "w", encoding="utf-8") as f:
        f.write(new)


def check(firmware):
    """Alle Sprachdateien prüfen; Deutsch und Englisch müssen vollständig sein."""
    ok = True
    for name in sorted(os.listdir(os.path.join(firmware, "lang"))):
        if not name.endswith(".txt"):
            continue
        try:
            _, missing = load(firmware, name[:-4])
            if missing and name in ("de.txt", "en.txt"):
                raise LangError("lang/%s: es fehlen %s" % (name, ", ".join(missing)))
            print("%s: ok%s" % (name, ", %d Texte fehlen" % len(missing) if missing else ""))
        except LangError as e:
            print(e)
            ok = False
    return ok


if __name__ == "__main__":
    fw = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if sys.argv[1:] == ["--check"]:
        sys.exit(0 if check(fw) else 1)
    if len(sys.argv) != 3:
        sys.exit("Aufruf: gen_lang.py --check | <code> <Ausgabeordner>")
    try:
        write(fw, sys.argv[1], sys.argv[2])
    except LangError as e:
        sys.exit(str(e))
else:
    Import("env")  # noqa: F821
    code = env.GetProjectOption("custom_lang")  # noqa: F821
    if env["PIOPLATFORM"] != "native":   # Host-Tests prüfen immer die Texte aus platformio.ini
        code = os.environ.get("SAUNA_LANG") or code
    gen = os.path.join(env.subst("$BUILD_DIR"), "gen")  # noqa: F821
    try:
        write(env["PROJECT_DIR"], code, gen)  # noqa: F821
    except LangError as e:
        sys.stderr.write(str(e) + "\n")
        env.Exit(1)  # noqa: F821
    env.Append(CPPPATH=[gen])  # noqa: F821
