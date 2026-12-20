#!/usr/bin/env python3
"""Schreibt die serielle Ausgabe des ESP32 als JSONL in eine Datei und leitet Tastatureingaben weiter.
Aufruf: python -I tools/seriallog.py <port> <name>.jsonl      (pip install pyserial)
Während der Aufnahme z. B. `mark Ein`, `mark Temp 58C bestaetigt` tippen: alles danach trägt dieses Label."""
import sys, threading, time, json
import serial

port, out = sys.argv[1], sys.argv[2]
ser = serial.Serial(port, 115200, timeout=0.2)

def send_input():
    for line in sys.stdin:
        ser.write(line.encode() if line.endswith("\n") else (line + "\n").encode())
threading.Thread(target=send_input, daemon=True).start()

with open(out, "a", encoding="utf-8") as f:
    while True:
        raw = ser.readline().decode(errors="replace").strip()
        if not raw:
            continue
        if raw.startswith("{"):
            try:
                d = json.loads(raw)
            except ValueError:
                continue
            d["pc_time"] = time.time()
            f.write(json.dumps(d) + "\n"); f.flush()
        print(raw)
