#!/usr/bin/env python3
"""Wie seriallog.py, aber per WLAN: liest /log vom ESP32 (Polling) und sendet Eingaben als POST /cmd.
Aufruf: python -I tools/wlanlog.py <host> <name>.jsonl [--max-min N]
Beendet sich selbst nach N Minuten (Standard 120), damit kein vergessener Logger das Gerät tagelang belastet (mehrere vergessene Logger machen das Gerät lahm).
Passwort: Umgebungsvariable OTA_PASSWORD oder firmware/include/secrets.h. Benutzer: sauna.
Eingaben wie `mark Ein`, `note -20 temp=62`, `status` tippen. Nur Standardbibliothek.
PC-Zeit (pc_time) = Abholzeitpunkt, ±Poll-Intervall gegenüber dem Eintreffen (Hypothese: <1 s, reicht für ANALYZE_WINDOW)."""
import base64, http.client, json, os, re, sys, threading, time
from pathlib import Path

# Nicht enger als 2 s pollen: Der ESP-Webserver (Display-Env) hing nach ca. 2 min, solange wlanlog alle 0,5 s und parallel die
# Analyse-Seite abfragten; ohne wlanlog lief die Seite stabil.
POLL_S = 2.0   # 2 s (Ring 64 Zeilen, bei einer Sitzung ca. 8 Zeilen/s)

def password():
    if os.environ.get("OTA_PASSWORD"):
        return os.environ["OTA_PASSWORD"]
    hdr = Path(__file__).resolve().parent.parent / "firmware" / "include" / "secrets.h"
    m = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]*)"', hdr.read_text(encoding="utf-8"))
    if not m:
        sys.exit("OTA_PASSWORD nicht gefunden.")
    return m.group(1)

def main():
    args = sys.argv[1:]
    max_min = 120.0
    if "--max-min" in args:
        i = args.index("--max-min")
        try: max_min = float(args[i + 1])
        except (IndexError, ValueError): sys.exit(__doc__)
        del args[i:i + 2]
    if len(args) != 2:
        sys.exit(__doc__)
    host, out = args
    deadline = time.time() + max_min * 60
    auth = {"Authorization": "Basic " + base64.b64encode(f"sauna:{password()}".encode()).decode()}

    def req(method, path, body=None):
        c = http.client.HTTPConnection(host, 80, timeout=5)
        try:
            c.request(method, path, body=body, headers=auth)
            r = c.getresponse()
            return r.status, r.getheader("X-Next"), r.read().decode("utf-8", errors="replace")
        finally:
            c.close()

    def send_input():
        for line in sys.stdin:
            try:
                st, _, _ = req("POST", "/cmd", line.strip())
                print(f"> {line.strip()}", flush=True)
                if st != 200:
                    print(f"[wlanlog] /cmd HTTP {st}", file=sys.stderr)
            except OSError as e:
                print(f"[wlanlog] Befehl nicht gesendet: {e}", file=sys.stderr)
    threading.Thread(target=send_input, daemon=True).start()

    since = 0
    # Textzeilen (# …, Eingaben, Notes) landen zusätzlich in <out>.txt, damit ein Lauf vollständig nachlesbar ist (sonst nur Konsole + ESP-Ring)
    with open(out, "a", encoding="utf-8") as f, open(str(Path(out).with_suffix(".txt")), "a", encoding="utf-8") as ft:
        while True:
            if time.time() >= deadline:
                print(f"[wlanlog] Zeitgrenze von {max_min:g} min erreicht, beendet.")
                return
            try:
                st, nxt, body = req("GET", f"/log?since={since}")
                if st != 200:
                    sys.exit(f"/log: HTTP {st}")
                now = time.time()
                for raw in body.splitlines():
                    raw = raw.strip()
                    if raw.startswith("{"):
                        try:
                            d = json.loads(raw)
                        except ValueError:
                            continue
                        d["pc_time"] = now
                        f.write(json.dumps(d) + "\n"); f.flush()
                    else:
                        ft.write(raw + "\n"); ft.flush()
                    print(raw, flush=True)
                since = int(nxt) if nxt else since
                # ESP neu gestartet (Sequenz kleiner als unsere): von vorn
            except (OSError, http.client.HTTPException) as e:
                print(f"[wlanlog] {e}; neuer Versuch", file=sys.stderr)
                time.sleep(2)
            time.sleep(POLL_S)

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
