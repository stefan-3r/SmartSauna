#!/usr/bin/env python3
"""Sauna-Steuerung Firmware-CLI: Build, USB-Flash und HTTP-OTA (ElegantOTA).

    python -I scripts/fw.py build [--env ...]   (ohne --env: alle aus ALL_ENVS, ohne Test-Envs)
    python -I scripts/fw.py usb [--port COM4] [--env ...]       (flasht auch Bootloader und Partitionstabelle)
    python -I scripts/fw.py ota --host 192.0.2.89 [--skip-build] [--env ...]
    python -I scripts/fw.py pinreset --host 192.0.2.89 | --port COM4   (Code der Kindersicherung vergessen)
    python -I scripts/fw.py usb --pin-reset ...                   (flashen und danach den Code löschen)
    python -I scripts/fw.py test [--install-zig]                  (native Unity-Tests, braucht g++ auf dem Host)
    python -I scripts/fw.py hostcc [--install-zig]                (nur Host-Compiler einrichten/prüfen)
Ohne gcc/g++ (Container, kein Root): Ersatz ziglang im venv /tmp/gv mit Wrappern in /tmp/zigbin. Die Installation per pip
läuft nur mit --install-zig (nur nach eigener Entscheidung); vorhandenes venv wird ohne Flag genutzt.
Standard-Env für usb/ota: d1mini32_display (PIO_ENV).

Host-IP per --host oder SAUNA_HOST (Umgebung / firmware/.env.local, gitignored).
Zugang: Benutzer "sauna", Passwort = OTA_PASSWORD aus include/secrets.h.
Im Container baut Linux getrennt (PLATFORMIO_BUILD_DIR/CORE_DIR ausserhalb des Projekts).
"""
import argparse, hashlib, http.client, os, re, shutil, subprocess, sys, time, uuid, base64
from pathlib import Path

FIRMWARE_DIR = Path(os.path.abspath(__file__)).parent.parent
PIO_ENV = "d1mini32_display"   # Standard für usb/ota
ALL_ENVS = ["d1mini32", "d1mini32_dev", "d1mini32_dev_ui", "d1mini32_display", "d1mini32_display_dev"]   # build ohne --env; Test-Envs (_tx) nie
ADC_ENV = "d1mini32_adc"   # Analyse + ADC-Pegelmessung, nur auf Wunsch
ADC_TX_ENV = "d1mini32_adc_tx"   # Sendetest + ADC-Pegelmessung, nur explizit per --env (SAFETY.md)
TX_ENV = "d1mini32_tx"   # Sendetest: nur explizit per --env, nie im Standard-Build (SAFETY.md)
APP_SLOT = 0x1E0000   # App-Slot laut partitions.csv (1,875 MB)
IS_WINDOWS = os.name == "nt"


def load_env_local():
    path = FIRMWARE_DIR / ".env.local"
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if line and not line.startswith("#") and "=" in line:
                k, v = line.split("=", 1)
                os.environ.setdefault(k.strip(), v.strip())


def find_pio():
    """Aufruf von PlatformIO als Argumentliste."""
    # Windows: Smart App Control blockiert den unsignierten pip-Starter pio.exe, deshalb über das Python des penv starten.
    penv_py = Path.home() / ".platformio/penv/Scripts/python.exe"
    if IS_WINDOWS and penv_py.is_file():
        return [str(penv_py), "-m", "platformio"]
    for c in (shutil.which("pio"), "/tmp/pio-venv/bin/pio"):
        if c and Path(c).is_file():
            return [c]
    sys.exit("pio nicht gefunden.")


def build_dir():
    return Path(os.environ.get("PLATFORMIO_BUILD_DIR") or FIRMWARE_DIR / ".pio" / "build")


def linux_dirs():
    if not IS_WINDOWS:   # Linux baut getrennt vom Windows-.pio im geteilten Ordner
        os.environ.setdefault("PLATFORMIO_BUILD_DIR", "/tmp/pio-build/sauna")
        os.environ.setdefault("PLATFORMIO_LIBDEPS_DIR", "/tmp/pio-build/sauna-libdeps")
        os.environ.setdefault("PLATFORMIO_CORE_DIR", "/tmp/pio-core")


ZIG_VENV = Path(os.environ.get("ZIG_VENV", "/tmp/gv"))
ZIG_BIN = Path("/tmp/zigbin")
ZIG_WRAPPERS = {"gcc": "cc", "cc": "cc", "g++": "c++", "c++": "c++", "ar": "ar", "ranlib": "ranlib"}


def host_cc_env(install=False):
    """Umgebung mit gcc/g++: System-Compiler, sonst ziglang-Wrapper (idempotent, installiert nur mit install=True)."""
    env = dict(os.environ)
    if shutil.which("gcc") and shutil.which("g++"):
        return env
    py = ZIG_VENV / "bin" / "python"
    def zig_ok():
        return py.is_file() and subprocess.call([str(py), "-m", "ziglang", "version"],
                                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0
    if not zig_ok():
        if not install:
            sys.exit("Kein gcc/g++ und kein ziglang in %s. Mit Nutzerfreigabe: --install-zig (pip install ziglang im venv)." % ZIG_VENV)
        if not py.is_file() and subprocess.call([sys.executable, "-m", "venv", str(ZIG_VENV)]) != 0:
            sys.exit("venv konnte nicht angelegt werden.")
        if subprocess.call([str(py), "-m", "pip", "install", "--quiet", "ziglang"]) != 0 or not zig_ok():
            sys.exit("ziglang-Installation fehlgeschlagen.")
    ZIG_BIN.mkdir(parents=True, exist_ok=True)
    for name, sub in ZIG_WRAPPERS.items():
        w = ZIG_BIN / name
        body = f'#!/bin/sh\nexec "{py}" -m ziglang {sub} "$@"\n'
        if not w.is_file() or w.read_text() != body:
            w.write_text(body)
            w.chmod(0o755)
    env["PATH"] = f"{ZIG_BIN}{os.pathsep}{env.get('PATH', '')}"
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", "/tmp/zig-cache")   # Cache behalten: Folgeläufe sind schnell
    env.setdefault("ZIG_LOCAL_CACHE_DIR", "/tmp/zig-cache")
    return env


def run_pio(args, env=None):
    return subprocess.call(find_pio() + ["run", "-e", env or PIO_ENV] + args, cwd=FIRMWARE_DIR)


def password():
    m = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]*)"', (FIRMWARE_DIR / "include/secrets.h").read_text(encoding="utf-8"))
    if not m:
        sys.exit("OTA_PASSWORD nicht in include/secrets.h.")
    return m.group(1)


def http_request(host, method, path, headers, body=None, timeout=15):
    conn = http.client.HTTPConnection(host, 80, timeout=timeout)
    try:
        conn.request(method, path, body=body, headers=headers)
        r = conn.getresponse()
        return r.status, r.read().decode("utf-8", errors="replace")
    finally:
        conn.close()


def cmd_ota(args, env):
    host = args.host or os.environ.get("SAUNA_HOST")
    if not host:
        sys.exit("--host <IP> oder SAUNA_HOST setzen (mDNS geht in Containern meist nicht).")
    auth = {"Authorization": "Basic " + base64.b64encode(f"sauna:{password()}".encode()).decode()}
    if not args.skip_build and run_pio([], env) != 0:
        sys.exit("Build fehlgeschlagen.")
    binary = build_dir() / env / "firmware.bin"
    if not binary.is_file():
        sys.exit(f"{binary} fehlt.")
    data = binary.read_bytes()
    if len(data) > APP_SLOT:
        sys.exit(f"{len(data)} Bytes passen nicht in den OTA-Slot ({APP_SLOT}).")
    md5 = hashlib.md5(data).hexdigest()
    print(f"{len(data)} Bytes, MD5 {md5}")
    def device_cmd(line, timeout=5):
        try:
            return http_request(host, "POST", "/cmd", dict(auth, **{"Content-Type": "text/plain"}), line, timeout=timeout)[0] == 200
        except OSError:
            return False

    def wait_up(seconds):
        end = time.time() + seconds
        while time.time() < end:
            try:
                http_request(host, "GET", "/state", auth, timeout=3)
                return True
            except OSError:
                time.sleep(1.5)
        return False

    def upload():
        st, body = http_request(host, "GET", f"/ota/start?mode=firmware&hash={md5}", auth)
        if st != 200:
            raise OSError(f"OTA-Start abgelehnt: HTTP {st} {body[:200]}")
        b = uuid.uuid4().hex
        payload = (f'--{b}\r\nContent-Disposition: form-data; name="file"; filename="firmware.bin"\r\n'
                   f"Content-Type: application/octet-stream\r\n\r\n").encode() + data + f"\r\n--{b}--\r\n".encode()
        st, body = http_request(host, "POST", "/ota/upload",
                                dict(auth, **{"Content-Type": f"multipart/form-data; boundary={b}"}), payload, timeout=120)
        if st != 200:
            raise OSError(f"Upload fehlgeschlagen: HTTP {st} {body[:200]}")

    # Speicher freiräumen (MQTT trennen, Puffer freigeben); schlägt der Upload trotzdem fehl: einmal Neustart und wiederholen
    # (Ursache solcher Fehlschläge ist meist wenig freier Heap nach längerer Laufzeit).
    for versuch in (1, 2):
        device_cmd("ota prep")
        time.sleep(1.0)
        try:
            upload()
            break
        except OSError as e:
            print(f"Versuch {versuch}: {e}")
            if versuch == 2:
                sys.exit(f"{host}: OTA fehlgeschlagen. Leistungseinheit ausschalten, Reset (Taste am D1 mini32) und erneut versuchen.")
            print("Neustart des Geräts und zweiter Versuch...")
            device_cmd("reboot")
            time.sleep(6)
            if not wait_up(60):
                sys.exit(f"{host} kommt nach dem Neustart nicht zurück.")
    print("Upload fertig ('Success'), warte auf Neustart...")
    time.sleep(4)
    end = time.time() + 45
    while time.time() < end:
        try:
            http_request(host, "GET", "/log?since=2000000000", auth, timeout=3)   # nicht /ota/start: das öffnet eine Update-Sitzung
            print("Gerät antwortet wieder.")
            return 0
        except OSError:
            time.sleep(1.5)
    print("WARNUNG: keine Antwort nach 45 s.")
    return 1


# Läuft mit einem Python, das pyserial hat (PlatformIO bringt es mit). DTR/RTS aus, damit das Öffnen möglichst keinen Reset auslöst.
SERIAL_RESET = """
import sys, time, serial
from serial.tools import list_ports
port = sys.argv[1]
if not port:
    found = [p.device for p in list_ports.comports() if p.vid]
    if len(found) != 1: sys.exit("Port bitte mit --port angeben (gefunden: %s)" % ", ".join(found))
    port = found[0]
s = serial.Serial(); s.port = port; s.baudrate = 115200; s.timeout = 0.5; s.dtr = False; s.rts = False; s.open()
end = time.time() + 30
next_send = time.time() + 3
while time.time() < end:
    if time.time() >= next_send: s.write(b"\\npin reset\\n"); next_send = time.time() + 3
    if b"# pin:" in s.readline(): print("Kindersicherung zurueckgesetzt."); sys.exit(0)
sys.exit("Keine Bestaetigung vom Geraet.")
"""


def serial_pin_reset(port):
    home = Path.home() / ".platformio/penv"
    for py in (sys.executable, str(home / "Scripts/python.exe"), str(home / "bin/python"), "/tmp/pio-venv/bin/python"):
        if Path(py).is_file() and subprocess.call([py, "-c", "import serial"], stderr=subprocess.DEVNULL) == 0:
            return subprocess.call([py, "-c", SERIAL_RESET, port or ""])
    sys.exit("Kein Python mit pyserial gefunden.")


def cmd_pinreset(args):
    if args.port:
        return serial_pin_reset(args.port)
    host = args.host or os.environ.get("SAUNA_HOST")
    if not host:
        sys.exit("--host <IP>, SAUNA_HOST oder --port <USB-Port> angeben.")
    auth = "Basic " + base64.b64encode(f"sauna:{password()}".encode()).decode()
    st, body = http_request(host, "POST", "/pin/reset", {"Authorization": auth, "Content-Type": "text/plain"}, "")
    if st != 200:
        sys.exit(f"Abgelehnt: HTTP {st} {body[:200]}")
    print("Kindersicherung zurueckgesetzt.")
    return 0


def main():
    load_env_local()
    linux_dirs()
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build"); b.add_argument("--env", choices=ALL_ENVS + [TX_ENV, ADC_ENV, ADC_TX_ENV])
    u = sub.add_parser("usb"); u.add_argument("--port"); u.add_argument("--env", choices=ALL_ENVS + [TX_ENV, ADC_ENV, ADC_TX_ENV]); u.add_argument("--pin-reset", action="store_true")
    r = sub.add_parser("pinreset"); r.add_argument("--host"); r.add_argument("--port")
    o = sub.add_parser("ota"); o.add_argument("--host"); o.add_argument("--skip-build", action="store_true"); o.add_argument("--env", choices=ALL_ENVS + [TX_ENV, ADC_ENV, ADC_TX_ENV])
    t = sub.add_parser("test"); t.add_argument("--install-zig", action="store_true")
    h = sub.add_parser("hostcc"); h.add_argument("--install-zig", action="store_true")
    a = ap.parse_args()
    if a.cmd == "build":
        return max(run_pio([], e) for e in ([a.env] if a.env else ALL_ENVS))
    if a.cmd == "test":
        return subprocess.call(find_pio() + ["test", "-e", "native", "-e", "native_tx", "-e", "native_nosteam", "-e", "native_nohint", "-e", "native_nooptions"], cwd=FIRMWARE_DIR, env=host_cc_env(a.install_zig))
    if a.cmd == "hostcc":
        host_cc_env(a.install_zig)
        print("Host-Compiler bereit.")
        return 0
    if a.cmd == "usb":
        rc = run_pio(["-t", "upload"] + (["--upload-port", a.port] if a.port else []), a.env)
        return serial_pin_reset(a.port) if a.pin_reset and rc == 0 else rc
    if a.cmd == "pinreset":
        return cmd_pinreset(a)
    return cmd_ota(a, a.env or PIO_ENV)


if __name__ == "__main__":
    sys.exit(main())
