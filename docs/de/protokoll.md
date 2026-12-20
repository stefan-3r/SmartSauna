# Griffin-Bus: konsolidierter Stand (Top-down)

**Zweck:** Das Protokoll in der Form, wie wir es heute verstehen, von der Aufgabenverteilung bis zur Elektronik. Nur der letzte Stand, keine Historie.
**Belege:** Alle Aussagen stammen aus Mitschnitten des Busses und aus dem Betrieb der Steuerung an einem Ofen; die Rohmitschnitte gehören nicht zum Repo. Jede Aussage trägt eine Konfidenz.
**Änderungsregel:** Neue Erkenntnisse mit Konfidenz hier eintragen und, wenn möglich, einen kurzen dekodierten Auszug im Pull Request beilegen.

## Ziel

**Die Saunasteuerung (Ofen, Temperatur, Dauer, Feuchte/Verdampfer, Lüfter, Anzeige der Ist-Werte) soll vollständig über den ESP32 laufen**, an Stelle des Griffin-Bedienteils, mit unveränderter Leistungseinheit. Das Protokoll wird daher so weit analysiert, bis jeder dafür nötige Befehl und jede Antwort verstanden und von uns erzeugbar ist. Die LE beantwortet unsere Telegramme zuverlässig; offen sind nur die Punkte mit niedriger Konfidenz unten.

## Rahmung

Der Bus ist **normales UART 8N1, nicht invertiert** (Ruhe = A>B), Prüfsumme **CRC-16/XMODEM** ab dem zweiten Byte <sub>🟢10</sub> (Griffin-Mitschnitte, LE-Antworten, eigene beantwortete Sendungen). Alle Hexwerte in dieser Datei sind **wahre Bytes**.

## Konfidenz-Marker

Hinter jeder Aussage klein: <sub>🔴1–3 vermutet/ganz unsicher</sub> · <sub>🟠4–5 Hypothese mit wenig Belegen</sub> · <sub>🟡6–7 wahrscheinlich</sub> · <sub>🟢8–10 gemessen/reproduziert (10 = durch Nachbau bestätigt)</sub>.

## Inhalt

1 [Rollen](#1-aufgabenverteilung) · 2 [Kommunikationsmuster](#2-kommunikationsmuster) · 3 [Abläufe](#3-abläufe) · 4 [Telegramme](#4-telegramme) · 5 [Bytes und Bits](#5-bytes-und-bits) · 6 [Elektronik](#6-elektronik-und-physik) · 7 [Hinweise zum Senden](#7-hinweise-zum-senden)

---

## 1. Aufgabenverteilung

|                | Leistungseinheit (LE)                                                                                                                        | Bedienteil (BT, Griffin)                                          |
| -------------- | -------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| Aufgabe        | schaltet Netzspannung (400 V): Heizrelais, Verdampfer, Lüfter; misst Temperatur und Feuchte; enthält den Übertemperaturschutz <sub>🟢9</sub> | Tasten und Anzeige, hält die Bedienlogik <sub>🟢9</sub>           |
| Bus-Rolle      | antwortet auf jedes Telegramm des BT (Hälfte B) <sub>🟢9</sub>                                                                               | sendet im festen Takt (Master, Hälfte A) <sub>🟢9</sub>           |
| Versorgung     | liefert ca. +13 V auch ohne BT <sub>🟢9</sub>                                                                                       | wird über den Bus versorgt (ca. 15 mA) <sub>🟢8</sub>             |
| Sollwerte      | übernimmt Soll-Temperatur, Dauer, Feuchte per Befehl und liefert sie auf Abfrage zurück <sub>🟢9</sub>               | stellt sie am Gerät ein und schickt sie als Befehl <sub>🟢8</sub> |
| Regelung       | LE regelt Temperatur und Feuchte selbst (Zweipunktregelung, Schaltbit 0x80) <sub>🟢8</sub>                                                   | gibt nur Sollwerte vor <sub>🟢9</sub>                             |
| Dauer/Restzeit | **zählt herunter und liefert die Restdauer in jeder `65`-Antwort** <sub>🟢8</sub>; am Ende beendet die LE selbst <sub>🟢9</sub>         | zeigt die Restzeit an (aus der `65`-Antwort) <sub>🟢9</sub>       |

Unser ESP32 ersetzt das BT. Die LE bleibt unangetastet (Sicherheitsregeln: `SAFETY.md`).

## 2. Kommunikationsmuster

- **Master/Slave im festen Takt:** alle **0,498 s** (497,6 ms) ein Telegramm („Slot“) des BT, die LE antwortet auf jedes <sub>🟢9</sub>. Das BT schaltet seinen Treiber im Ruhepegel ein (78–181 µs vor dem Startbit) und 60–410 µs nach dem Stoppbit wieder aus; die LE schaltet ihren Treiber 1,1–1,6 ms danach ein (Ruhepegel), sendet den Vorspann `CC CC CC CC F0` und dann ihre Antwort, erstes Byte 2,5–3,0 ms nach dem Ende des BT-Telegramms <sub>🟢9</sub>.
- **Längen:** Das Längenbyte L = 0x41 + Anzahl Bytes (Code + Daten): `42` Abfrage (nur Code), `43` an/aus-Befehle, `44` 16-Bit-Sollwerte, `45`/`48` Zusatzbefehle; Antworten auf `64`/`65`/`25` haben L = `48` (Code + 6 Bytes) <sub>🟢10</sub>.
- **12-Slot-Raster (5,97 s):** Das BT fragt zyklisch `64` (Schaltzustand), `65` (Ist-Werte, Restdauer), `25` (Nachlauf) in drei aufeinanderfolgenden Slots, danach folgen 9 **freie Slots** <sub>🟢8</sub>. In freien Slots kommen Befehle (bei Bedienung, je einer pro Slot) und `B7` alle 62 Slots (30,85 s), selten `8C`, `51` <sub>🟡6</sub>. Unser ESP fährt dasselbe Raster (`tx session`) und wird beantwortet <sub>🟢9</sub>.
- **Antwort-Inhalt:** Die LE wiederholt den Code (bei Befehlen auch die Daten) und hängt ihre Daten und CRC an; das Echo taugt als Quittung <sub>🟢9</sub>.
- **Zwei Absender:** Bitzeit BT 127,2 µs (7862 Bd), LE 128,0 µs (7812 Bd) <sub>🟢9</sub>; ein UART mit 7840 Bd liest beide.

## 3. Abläufe

| Ablauf                          | Telegrammfolge (BT → LE)                                                                                                                                                                                                                                                                                                                    | Konfidenz       |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------- |
| **Einschalten der LE**          | ca. 0,5 s danach Anmeldung `5C 01`, 0,5 s später `9B 03`, 3 s Pause, dann Dauerzyklus `64/65/25`; am eigenen Sender nachgebaut und beantwortet                                                                                                                                                                                    | <sub>🟢9</sub>  |
| **BT an laufende LE stecken**   | gleiche Folge ca. 0,6 s nach dem Anstecken; LE antwortet auf alles                                                                                                                                                                                                                                                                          | <sub>🟢8</sub>  |
| **Dauerbetrieb**                | 12-Slot-Raster (§2)                                                                                                                                                                                                                                                                                                                         | <sub>🟢8</sub>  |
| **Ofen ein**                    | `28 lo hi` (Soll-T), `1E lo hi` (Dauer), `22 01` (Ofen ein), `24 00 00 00 00 lo hi` (Nachlaufzeit, Griffin `8C 0A` = 45 min, wir `00 00`), `96 00 00 01` (ohne `96` kein Nachlauf am Programmende) in aufeinanderfolgenden Slots                                                                                                   | <sub>🟢8</sub>  |
| **Verdampfer ein**              | `52 H` (Soll-Feuchte), `28`, `1E`, `50 01`, `24`, `96`; nach jeder Feuchteänderung erneut `28`                                                                                                                                                                                                                                              | <sub>🟢9</sub>  |
| **Sollwert ändern**             | der jeweilige Befehl (`28`, `1E`, `52`)                                                                                                                                                                                                                                                                                                     | <sub>🟢8</sub>  |
| **Lüfter an/aus**               | `32 01` / `32 00`; LE schaltet sofort (am eigenen Sender nachgebaut, Schaltbyte `00`→`04`→`00`)                                                                                                                                                                                                                                             | <sub>🟢10</sub> |
| **Ofen aus**                    | `22 00`, danach `1E 00 00`; danach Nachlauf 45 min (Schaltbyte `98`: Lüfter + Trocknungsheizung); zweites Aus → `88` (nur Lüften); **`8C` beendet den Nachlauf**                                                                                                                                                                  | <sub>🟢9</sub>  |
| **Dauer läuft ab**              | Restdauer in `65` → `00 00`, Schaltbyte → Nachlauf (Nachlauf: Lüfter an, Anzeige „40 °C, 0:45“); beim Übergang **kein** Befehl vom BT, die LE beendet selbst                                                                                                                        | <sub>🟢8</sub>  |
| **Wasser leer**                 | LE schaltet die **Verdampferheizung selbst aus** (Heizbit 0x08 weg, Schaltbit 0x20 bleibt), Ofen läuft weiter, BT zeigt „Wasserbehälter leer!“; Alarm in `64` Byte 3 = `20`; Reset-Taster allein ohne Wirkung; **Quittung: Verdampfer aus `50 00`** (Alarm weg schon vor dem erneuten Einschalten), dann Folge `52`, `28`, `50 01` | <sub>🟢9</sub>  |
| **Soll abfragen**               | `23` Ofen, `51` Verdampfer, `29` Soll-T (ganze °C), `53` Soll-Feuchte (%): Abfragecode = Setzcode + 1, Antwort 1 Byte; das BT fragt sie im Leerlauf                                                                                                                                                                               | <sub>🟢8</sub>  |
| **Bedienteil weg (Funkstille)** | LE läuft weiter und schaltet erst am Dauerende ab                                                                                                                                                                                                                                                       | <sub>🟢9</sub>  |

## 4. Telegramme

**Aufbau** <sub>🟢10</sub>

```
BT:                  54 51 L 09 07 51 <Code> <Daten> <CRC hi> <CRC lo>
LE:  CC CC CC CC F0  54 52 L 07 0A 51 <Code> <Daten> <CRC hi> <CRC lo>
```

L = 0x41 + Anzahl (Code + Daten); CRC-16/XMODEM über alle Bytes ab dem zweiten. Ob `51`/`52` und `09 07`/`07 0A` Adressen sind, ist offen <sub>🔴3</sub>.

**Abfragen** (nur Code)
| Code | Antwort der LE (Daten) | Konfidenz |
|---|---|---|
| `64` | Schaltbyte, Heizbits, Wasser, `b4`, Zähler, `b6` (§5) | Schaltbyte <sub>🟢10</sub>, Heizbits <sub>🟢8</sub>, Wasser <sub>🟢9</sub>, Rest <sub>🔴3</sub> |
| `65` | Restdauer (s, 16 Bit LE), `00 00`, Ist-Temperatur °C, Ist-Feuchte % | <sub>🟢9</sub> |
| `25` | `00 00 00 00`, Nachlauf (s, 16 Bit LE) | <sub>🟢8</sub> |
| `B7` | `D2` konstant | Bedeutung <sub>🔴2</sub> |
| `51` | `00` | Bedeutung <sub>🔴2</sub> |

**Befehle** (LE quittiert mit Echo von Code und Daten)
| Telegramm | Bedeutung | Konfidenz |
|---|---|---|
| `28 lo hi` | Soll-Temperatur in 0,1 °C (`58 02` = 60,0 °C, `84 03` = 90,0 °C) | <sub>🟢9</sub> |
| `1E lo hi` | Dauer in s (`40 38` = 4:00 h); `00 00` = Aus | <sub>🟢9</sub> |
| `52 H` | Soll-Feuchte in % (`46` = 70 %) | <sub>🟢9</sub> |
| `22 01` / `22 00` | Ofen ein / aus (am eigenen Sender bestätigt) | <sub>🟢9</sub> |
| `50 01` / `50 00` | Verdampfer an / aus; wirkt nur mit Soll-Feuchte und Dauer (Griffin-Folge), dann Schaltbyte `60` | <sub>🟢9</sub> |
| `32 01` / `32 00` | Lüfter an / aus | <sub>🟢10</sub> |
| `3C 01` / `3C 00` | Licht an / aus (Schaltbyte 0x01) | <sub>🟢8</sub> |
| `8C` (ohne Daten) | **Nachlauf beenden** (Bedienteil und eigener Sender) | <sub>🟢9</sub> |
| `5C 01` | Anmeldung (nach Einschalten/Anstecken) | <sub>🟢9</sub> |
| `9B 03` | Anmeldung 2 | Inhalt <sub>🟢9</sub>, Funktion <sub>🔴2</sub> |
| `24 00 00 00 00 lo hi` | **Nachlaufzeit** in s für das Programmende (`8C 0A` = 45 min, `00 00` = kein Nachlauf); wirkt nur bei laufendem Programm, jederzeit umstellbar, nicht mehr im laufenden Nachlauf; Abfrage `25` | <sub>🟢9</sub> |
| `96 00 00 01` | nach Ofen ein; LE beantwortet `96` nur mit dem Code; ohne `96` läuft der Ofen gleich, aber Aus startet keinen Nachlauf (`00` statt `98`); `02`/`00` ohne sichtbare Wirkung | Festtext <sub>🟢8</sub>, Nachlauf <sub>🟢8</sub>, Sinn sonst <sub>🔴3</sub> |

## 5. Bytes und Bits

**Kodierung:** 16-Bit-Werte little endian, direkt (keine Invertierung) <sub>🟢9</sub>: Soll-Temperatur 0,1 °C, Dauer/Restdauer/Nachlauf in Sekunden, Ist-Temperatur °C, Feuchte % je ein Byte.

**Antwort auf `64`** (aktiv-high)
| Byte/Bit | Bedeutung | Konfidenz |
|---|---|---|
| 1: 0x01 | Licht | <sub>🟡7</sub> |
| 1: 0x04 | Lüfter | <sub>🟢10</sub> |
| 1: 0x10 | Ofen ein (im Nachlauf: Trocknungsheizung) | <sub>🟢9</sub> |
| 1: 0x08 | Bedeutung offen (in `98`, `88`, `58`) | <sub>🔴3</sub> |
| 1: 0x20 | Verdampfer | <sub>🟢9</sub> |
| 1: 0x40 | Soll-Feuchte > 0 bei laufendem Programm (Ofen mit `52 00` → `10`, mit 50 % → `50`; Dauer allein → `00`) | <sub>🟢8</sub> |
| 1: 0x80 | Nachlauf aktiv (`98` mit Trocknungsheizung, `88` nur Lüften) | <sub>🟢8</sub> |
| 2: 0x04 / 0x08 | Ofen heizt / Verdampfer heizt (Zweipunktregelung, Zyklus ca. 60 s) | <sub>🟢8</sub> |
| 3: 0x20 | Wasser leer (Alarm bis zur Quittung) | <sub>🟢9</sub> |
| 4–6 | Byte 4 `01` = Wasseralarm im laufenden Programm aufgetreten (bis Ofen aus) <sub>🟡6</sub>; Byte 5 = Heizzeit-Zähler (zählt nur bei Heizbit, Reset bei Programmstart und Wasseralarm) <sub>🟡7</sub>; Byte 6 = Heiz-Stellgröße/Regelabweichung (`FF` beim Aufheizen, `00` aus) <sub>🟠4</sub>; | |

## 6. Elektronik und Physik

- **Bus:** 4 Leiter, RS-485 differenziell <sub>🟢9</sub>. Adern: **A, B, GND, +13 V** <sub>🟢9</sub>. Kein Abschlusswiderstand in der LE nachgewiesen <sub>🟡6</sub>.
- **Pegel:** Bei sendendem Griffin A−B ca. **±4,5 V** <sub>🟢7</sub>; Ruhe 974 Ω zwischen A und B <sub>🟢8</sub>.
- **LE-Seite (ohne BT):** A ≈ 1,1 V, B ≈ 0,2 V gegen GND (A−B ≈ +0,9 V), +13 V: 13,3 V <sub>🟢8</sub>; mit BT: A 0,345 V, B 0,248 V, +13 V: 12,2 V <sub>🟢8</sub>. Quelle driftet ±0,1 V <sub>🟡7</sub>.
- **Unser Aufbau:** Sender SN75176BP (5 V, je 22 Ω in A/B, DE/RE auf GPIO26, DI GPIO17), Empfang RO des 75176 → 74HC4049 (invertierend) → GPIO16 (UART-RX invertiert); Echo der eigenen Sendung am Empfänger <sub>🟢9</sub>. Sendet bit- und zeitgenau wie das Griffin (Abweichung ≤ 7 µs) <sub>🟢9</sub>.
- **Analyse:** Der Bus wurde mit einem Logic Analyzer (24 MHz, Kanäle an A, B und GND, Abtastrate ≥ 500 kHz) mitgeschnitten und dekodiert. Das war nur für die Analyse nötig; für Nachbau und Betrieb braucht man keinen.

## 7. Hinweise zum Senden

Die LE verwirft schlecht gerahmte Telegramme: Ein Startbit-Puls nach DE an (≥ 35–40 µs → LE verwirft das Telegramm: 30 µs 3/3, 35 µs 1/3, ab 40 µs 0/3), falsche CRC, und ein Müllbyte nach dem Telegramm führen zu keiner Antwort <sub>🟢9</sub>. Mit der wahren Rahmung (UART nicht invertiert, Treiber im Ruhepegel an, kein Endbyte) beantwortet die LE jedes Telegramm <sub>🟢9</sub>. Nebenfrage: Tiefpegel ca. 1 V gegen Griffin < 0,44 V <sub>🟠4</sub>, derzeit ohne Auswirkung.
