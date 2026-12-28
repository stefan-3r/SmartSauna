# PlatformIO extra_script (pre): erzeugt build_info.h mit BUILD_INFO = "<letzte Aenderung> | <lokale Zeit>".
# Letzte Aenderung = Betreff des letzten Commits (+ "*" bei uncommitteten Aenderungen). Zeit = Europa/Berlin.
import os, subprocess, time
Import("env")

def git(*a):
    try:
        return subprocess.check_output(["git", *a], cwd=env["PROJECT_DIR"], text=True, encoding="utf-8",
                                       stderr=subprocess.DEVNULL).strip()
    except Exception:
        return ""

subject = git("log", "-1", "--format=%s") or "?"
if git("status", "--porcelain", "--", ".", ":!.vscode"):
    subject += " *"
subject = subject.replace('"', "'").replace("\\", "/")[:70]
try:
    from zoneinfo import ZoneInfo
    from datetime import datetime
    stamp = datetime.now(ZoneInfo("Europe/Berlin")).strftime("%Y-%m-%d %H:%M:%S")
except Exception:   # z. B. Windows ohne tzdata: lokale Zeit des Rechners
    stamp = time.strftime("%Y-%m-%d %H:%M:%S")
try:
    with open(os.path.join(env["PROJECT_DIR"], "..", "VERSION"), encoding="utf-8") as f:
        version = f.read().strip()
except OSError:
    version = "?"
# Stand nach dem Release: "0.6.0+2" = 2 Firmware-Commits nach Tag v0.6.0, "*" = uncommittet, "+?" = Tag fehlt. Ohne Git bleibt die Version.
if git("rev-parse", "--short", "HEAD"):
    ahead = git("rev-list", "--count", "v%s..HEAD" % version, "--", ".")
    dirty = "*" if git("status", "--porcelain", "--", ".", ":!.vscode") else ""
    if ahead != "0" or dirty:
        version += "+" + (ahead or "?") + dirty
gen = os.path.join(env.subst("$BUILD_DIR"), "gen")
os.makedirs(gen, exist_ok=True)
with open(os.path.join(gen, "build_info.h"), "w", encoding="utf-8") as f:
    rev = git("rev-parse", "--short", "HEAD") or "?"
    if git("status", "--porcelain", "--", ".", ":!.vscode"):
        rev += "*"
    f.write('#pragma once\n#define BUILD_INFO "%s | %s"\n#define BUILD_REV "%s"\n#define FW_VERSION "%s"\n' % (subject, stamp, rev, version))
env.Append(CPPPATH=[gen])
