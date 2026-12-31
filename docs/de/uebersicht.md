# Überblick: Saunasteuerung Harvia Griffin / Combi

Einstieg in 10 Minuten. Details stehen in den verlinkten Dokus; die Diagramme sind Mermaid und rendern auf GitHub und in VS Code.

**Was es ist:** Ein ESP32 ersetzt das Griffin-Bedienteil eines Harvia-Combi-Saunaofens. Er spricht auf dem 4-Leiter-Bus (RS-485) direkt mit der Leistungseinheit (LE), zeigt alles auf einem 3,5"-Touchdisplay und ist per Web-UI und MQTT (ioBroker) erreichbar. Die LE bleibt unangetastet: sie schaltet die 400 V und enthält den Übertemperaturschutz.

## 1. Systemübersicht

```mermaid
flowchart LR
    subgraph Sauna["Saunaofen Harvia Combi"]
        LE["Leistungseinheit<br/>400 V, Heizung, Verdampfer, Lüfter<br/>misst T und Feuchte<br/>Übertemperaturschutz"]
    end

    subgraph Platine["Eigene Platine 80 x 95 mm"]
        TR["RS-485-Transceiver<br/>SN75176 + Pegelanpassung"]
        ESP["ESP32 D1 mini32"]
        DISP["Display 3,5 Zoll<br/>ST7796S + Touch GT911"]
        TR <--> ESP
        ESP <--> DISP
    end

    NT["Hutschienen-Netzteil<br/>5 V"] --> Platine
    LE <-->|"Bus: A, B, GND<br/>ca. 7812 Baud"| TR
    ESP <-->|WLAN| MQTT["MQTT-Broker<br/>ioBroker"]
    ESP <-->|WLAN| WEB["Web-UI<br/>Browser"]
    TUER["Türsensor"] -->|via ioBroker| MQTT
```

Quellen: `docs/de/hardware.md`, `docs/de/platine.md` (Versorgung aus dem 5-V-Netzteil, nicht vom Bus), `docs/de/mqtt.md`.

### Hardware-Blockschaltbild der Platine

```mermaid
flowchart LR
    NT["Netzteil HDR-15-5<br/>5,1 bis 5,2 V am Board"] --> J3["J3<br/>Schraubklemme RM 5,08"]
    J3 --> D2["D2 1N5819<br/>Verpolschutz"]
    D2 --> F1["F1 PTC<br/>1,35 A hold"]
    F1 --> D1["D1 TVS<br/>P6KE6.8A"]
    D1 --> V5(("5-V-Schiene<br/>C1 470 uF"))
    V5 -->|"JP1: 5-V-Trennung"| ESP["ESP32 D1 mini32<br/>3,3 V intern"]
    V5 --> U1

    subgraph BUS["Busseite"]
        J1["J1 RJ10 4P4C<br/>GND, B, A<br/>+13 V unbeschaltet"]
        TVS["D3 / D4<br/>TVS A und B gegen GND"]
        RS["R3 / R4<br/>je 22 Ohm"]
        U1["U1 SN75176BP<br/>5 V, nur Senden aktiv<br/>DE und /RE gebrückt"]
        J1 --- TVS --- RS --- U1
    end

    ESP -->|"TX GPIO17"| U1
    ESP -->|"DE GPIO26<br/>R1 100 k nach GND"| U1
    U1 -->|"RO"| U2["U2 74HC4049<br/>invertierender Pegelwandler<br/>5 V nach 3,3 V"]
    U2 -->|"RX invertiert, GPIO16"| ESP
    ESP <-->|"SPI und I2C"| J4["J4 Pogo-Pads<br/>Display Waveshare 30896<br/>ST7796S + GT911"]
    ESP --- J5["J5 Reserve 1x8<br/>IN1 (über U2), IO4, IO13, IO39, IO19"]
    ESP --- J6["J6 1x4 (optional)<br/>I²C: Haptik"]
```

Pins: `firmware/include/config.h`, Anschlussbelegung: `docs/de/hardware.md`, Details: `docs/de/platine.md`.

## 2. Firmware-Schichten

Abhängigkeiten zeigen nur nach innen. Der Kern ist reines C++ und läuft auch auf dem PC (native Tests, Simulator).

```mermaid
flowchart TB
    subgraph FE["Frontends (gleichrangig: senden Cmd, lesen Snapshot)"]
        D["Display<br/>LVGL"]
        M["MQTT"]
        W["Web-UI"]
        DT["DevTools<br/>Analyse"]
    end
    subgraph KERN["Kern (pur, host-testbar)"]
        C["SaunaController<br/>Zustandsautomat, Timer, Startprüfung, Heizmodell"]
        V["ViewModel-Builder"]
    end
    subgraph PROTO["Protokoll und Anlage"]
        GP["GriffinPlant + GriffinDriver<br/>Sitzung, Planer"]
        CODEC["Frame-Codec, CRC-16/XMODEM"]
    end
    TX["TxGate: einziger Weg zum Bus"]
    HW["ESP32-UART-Adapter<br/>oder SimPlant am PC"]

    FE -->|"Cmd"| C
    C -->|"SaunaSnapshot"| FE
    C --- V
    C -->|"IPlant: PlantCommand / PlantStatus"| GP
    GP --> CODEC
    GP --> TX --> HW
```

Tasks (klassischer ESP32): `bus` (hoch), `control` (10 Hz), `ui` (nur hier LVGL), `net` (Kern 0). Austausch nur über Queue und Snapshot. Quelle: `docs/de/architektur.md` §3–7.

## 3. Bus: Takt und Telegramme

```mermaid
sequenceDiagram
    participant BT as ESP32 (ersetzt Bedienteil)
    participant LE as Leistungseinheit
    loop alle 0,498 s ein Slot
        BT->>LE: 54 51 L 09 07 51 Code Daten CRC
        Note over LE: ca. 2,5 bis 3 ms Pause
        LE-->>BT: CC CC CC CC F0 54 52 L 07 0A 51 Code Daten CRC
    end
```

**12-Slot-Raster (5,97 s):** Slot 1 `64` Schaltzustand, Slot 2 `65` Ist-Werte und Restdauer, Slot 3 `25` Nachlauf, danach 9 freie Slots für Befehle (je einer pro Slot).

| Befehl (Code) | Bedeutung | Wert |
| --- | --- | --- |
| `28` | Soll-Temperatur | 0,1 °C, 16 Bit |
| `1E` | Dauer | Sekunden, 16 Bit |
| `22` | Ofen | 01 ein, 00 aus |
| `52` / `50` | Soll-Feuchte / Verdampfer | % bzw. 01 ein, 00 aus |
| `32` | Lüfter | 01 an, 00 aus |
| `8C` | Nachlauf beenden | |

Schaltbyte der LE: 0x04 Lüfter, 0x10 Ofen, 0x20 Verdampfer. Der Bus ist ein normales UART 8N1, nicht invertiert. Konfidenz: `docs/de/protokoll.md`.

## 4. Betriebsautomat und UI

```mermaid
stateDiagram-v2
    [*] --> AUS
    AUS --> AUFHEIZEN: Heiß oder Feucht
    WARTET --> AUFHEIZEN: Heiß oder Feucht
    AUFHEIZEN --> BETRIEBSBEREIT: Ziele erreicht
    AUFHEIZEN --> WARTET: Aus oder Zeit abgelaufen
    BETRIEBSBEREIT --> WARTET: Aus oder Zeit abgelaufen
    WARTET --> LUEFTEN: Jetzt lüften oder Timer abgelaufen
    WARTET --> AUS: Überspringen
    LUEFTEN --> AUS: Abbrechen oder Countdown abgelaufen

    state "WARTET_AUF_LÜFTUNG" as WARTET
    state "LÜFTEN_NACHHEIZEN" as LUEFTEN
```

Kein Rückweg von BETRIEBSBEREIT nach AUFHEIZEN (verhindert Flattern). Das Zahnrad öffnet jederzeit die Einstellungen, das Programm läuft dabei weiter. Schlafmodus und Fehlerleiste laufen parallel, sie sind keine eigenen Zustände. Quelle: `docs/de/ui.md` §4–5.

## 5. Schreibmodus der echten Anlage

Autostart nach dem Boot in `d1mini32`, `d1mini32_display`, `d1mini32_dev_ui`; das alte Bedienteil bleibt ab.

```mermaid
stateDiagram-v2
    [*] --> Wartet: Boot
    Wartet --> Aktiv: 6 s kein fremdes Telegramm
    Aktiv --> Ruhend: Soll unverändert, Programm von LE übernommen
    Ruhend --> Aktiv: Soll ändert sich
    Aktiv --> Verloren: LE antwortet 3 Zyklen nicht
    Verloren --> Aktiv: Wiederanmeldung nach 30 s
    Aktiv --> Gesperrt: fremder Sender oder Sendefehler
    Wartet --> Gesperrt: fremder Sender
    Aktiv --> Gesperrt: live aus
    Gesperrt --> [*]: bleibt aus bis Neustart
```

Ruhend heißt: Sitzung steht, bis sich das Soll tatsächlich ändert (nach Neustart oder Verbindungsverlust). Quelle: `SAFETY.md`, `docs/de/sicherheit.md`.

## 6. Wo steht was

| Thema | Dokument |
| --- | --- |
| Protokollstand mit Konfidenz | `docs/de/protokoll.md` |
| Hardware und Platine | `docs/de/hardware.md`, `docs/de/platine.md` |
| Gehäuse | `docs/de/gehaeuse.md` |
| Firmware-Architektur | `docs/de/architektur.md` |
| Bedienoberfläche | `docs/de/ui.md` |
| MQTT-Schnittstelle | `docs/de/mqtt.md` |
| Sicherheit und Betrieb | `docs/de/sicherheit.md` |
| Build, Test, Deploy | `python3 -I firmware/scripts/fw.py build\|test\|ota` |
