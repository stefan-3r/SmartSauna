#pragma once
// DevTools (Analyzer-Konsole, /log, /cmd): nur in den DevTools-Envs (-DFEATURE_DEVTOOLS=1, docs/de/architektur.md Abschnitt 7).
// Türsensor per MQTT (`<prefix>/in/door`, docs/mqtt.md): 1 = Sensor vorhanden (ohne Meldung gilt die Tür als unbekannt, Fernstart gesperrt), 0 = kein Sensor, keine Türprüfung.
#ifndef DOOR_SENSOR_MQTT
#define DOOR_SENSOR_MQTT 1
#endif

// Reed-Türkontakt direkt am ESP (UNGETESTET): GPIO-Nummer, -1 = aus. Mit Reed hat der Kontakt Vorrang vor MQTT `in/door`.
// J5 der Platine: IN1 = IO34 (über invertierendes Gatter, Pull-up R8 auf der Platine), IO4/IO13 direkt (3,3 V, Pull-up intern: DOOR_SENSOR_PULLUP=1).
// DOOR_SENSOR_CLOSED_LEVEL = Pegel am GPIO bei geschlossener Tür. Schließer-Reed (Magnet an der Tür schließt) zwischen IN1 und GND: GPIO34 = 1 (Standard).
// Schließer-Reed zwischen IO4/IO13 und GND mit Pull-up: Tür zu = 0 (-DDOOR_SENSOR_CLOSED_LEVEL=0 -DDOOR_SENSOR_PULLUP=1). Öffner-Reed: Pegel umkehren.
#ifndef DOOR_SENSOR_PIN
#define DOOR_SENSOR_PIN -1
#endif
#ifndef DOOR_SENSOR_CLOSED_LEVEL
#define DOOR_SENSOR_CLOSED_LEVEL 1
#endif
#ifndef DOOR_SENSOR_PULLUP
#define DOOR_SENSOR_PULLUP 0
#endif

#ifndef FEATURE_DEVTOOLS
#define FEATURE_DEVTOOLS 0
#endif
// ADC-Pegelmessung (Befehl `adc`, Task 8 KB Stack, Histogramme, Puffer): nur im Env d1mini32_adc (Analyse + ADC), sonst aus (spart RAM/Flash).
#ifndef FEATURE_ADC
#define FEATURE_ADC 0
#endif
// Bedien-UI (UiRunner/ui-Task, Web-Seite "/" mit /ui, ui_json): im Analyse-Env d1mini32_dev aus (spart RAM und Flash), sonst an.
#ifndef FEATURE_UI
#define FEATURE_UI 1
#endif
// Schreibmodus der echten Anlage (platform/esp32/griffin_tx.*, SAFETY.md): nur in Envs mit -DFEATURE_LIVE=1 (und SAUNA_TX_BUILD_ALLOWED=1). Start immer im Empfang,
// Einschalten zur Laufzeit per `live an` (DevTools) bzw. POST /live (Admin), nie persistent.
// Autostart: `live an` wird beim Start selbst angefordert.
// Test- und Analyse-Envs starten nie selbst (SAFETY.md).
// Die Bus-Wache (6 s ohne Bedienteil, fremdes Telegramm beendet die Sitzung) bleibt.
#ifndef FEATURE_LIVE_AUTOSTART
#define FEATURE_LIVE_AUTOSTART 0
#endif
#ifndef FEATURE_LIVE
#define FEATURE_LIVE 0
#endif
// Display/Touch (LVGL) ist ein optionales Frontend (docs/de/architektur.md): ohne Display läuft alles, auch im DevMode. Nur im Env d1mini32_display (-DFEATURE_DISPLAY=1).
#ifndef FEATURE_DISPLAY
#define FEATURE_DISPLAY 0
#endif
// Display Waveshare 3.5inch RPi LCD (F), SKU 30896: ST7796S (SPI) + GT911 (I2C). Pinplanung (docs/hardware.md): SCLK/MOSI/MISO/CS und SDA/SCL sind die Standardpins
// des D1 mini32. DC, RST, BL, TP_RST, TP_INT sind Vorschläge ohne D-Beschriftung: am Board prüfen, ob die Pins herausgeführt sind (34/36 bleiben für den ADC frei).
#define PIN_LCD_SCLK 18
#define PIN_LCD_MOSI 23
#define PIN_LCD_MISO 19
#define PIN_LCD_CS    5
#define PIN_LCD_DC   25
#define PIN_LCD_RST  27
#define PIN_LCD_BL   32   // Backlight (PWM)
#define PIN_TP_SDA   21
#define PIN_TP_SCL   22
#define PIN_TP_RST   33
#define PIN_TP_INT   14
// Pins und Busparameter. Anpassen je nach Aufbau.
// 0 = Direktmodus ohne Transceiver: Leitung A über Spannungsteiler an PIN_BUS_RX, nur Empfang, TX/DE ungenutzt.
// 1 = SP3485-Modul (RO an PIN_BUS_RX, DI an PIN_BUS_TX, RTS an PIN_BUS_DE).
#define BUS_USE_TRANSCEIVER 1

#define PIN_BUS_RX   16   // D4: <- Modul TX-O (RO)
#define PIN_BUS_TX   17   // D3: -> Modul RX-I (DI), nur mit SAUNA_TX_BUILD_ALLOWED belegt
#define PIN_BUS_DE   26   // D0: -> Modul RTS (DE+RE); Sender startet AUS (LOW)

// Amplitudenmessung (nur DevTools, Befehl `adc`): ADC1-Pins (32-39; ADC2 kollidiert mit dem WLAN). 34/36 sind nur Eingang und kollidieren nicht mit der Displayplanung
// (docs/hardware.md); GPIO35 meiden (auf D32-Boards am Akku-Teiler, `_VBAT`). Teiler 3,128:1 = 10 kΩ (Bus→Pin) + 4,7 kΩ (Pin→Gelb) je Leitung, Abgriff am Bus-Knoten Rot/Orange.
#define PIN_ADC_A       34   // <- Teiler an Rot (A)
#define PIN_ADC_B       36   // <- Teiler an Orange (B), Beschriftung SVP/A0
#define ADC_DIV_RATIO   3.128f   // 10 kΩ oben, 4,7 kΩ unten

#define BUS_TX_BAUD        7862   // Hälfte A des Griffin: 127,2 µs/Bit (protocol.md, Abschnitt 1)
#define BUS_BAUD_DEFAULT   7840   // Mitte zwischen 7812 und 7862
#define BUS_RX_INVERT      false  // UART nicht invertiert: Ruhe = A>B (wahre Rahmung, protocol.md 30)
// Platine und Breadboard mit invertierendem Pegelwandler (74HC4049 statt HC4050, Schaltplan U2): GPIO16 liegt dann invertiert an RO, der UART muss NUR RX
// invertieren (TX bleibt normal). Standard 1; ohne Invertierung (alter HC4050-Aufbau): Build-Flag -DBUS_HW_RX_INVERT=0.
#ifndef BUS_HW_RX_INVERT
#define BUS_HW_RX_INVERT   1
#endif
#define GAP_TELEGRAM_US    8000   // Pause > 8 ms trennt Telegramme (Bedienteil -> Antwort der LE bis ca. 3 ms, nächstes Telegramm 498 ms)
#define LOG_CAPACITY       20     // Telegramme im RAM-Ringpuffer (nur DevTools, Befehl `log [n]`; je 232 B statisch, 20 = 4,6 KB). Vorher 100 = 23 KB: fehlte dem Heap für LVGL; alle Telegramme stehen ohnehin im Log
