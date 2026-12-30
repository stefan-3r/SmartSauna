/***************************************************************
 * Sauna_MQTT_Objekte: Namen, Beschreibungen, Einheiten und Rollen für mqtt.0.sauna.*
 * GENERIERT von tools/iobroker/gen.mjs aus tools/iobroker/objekte.json, hier nicht von Hand ändern
 * (Änderungen dort machen, danach 'node tools/iobroker/gen.mjs'). Vertrag und Broker-Einstellungen: docs/de/mqtt.md.
 * Einsatz: als Skript im JavaScript-Adapter anlegen; PREFIX an die eigene MQTT-Instanz anpassen.
 * Läuft beim Start einmal durch: nach einem Release mit neuen MQTT-Werten die neue Fassung einspielen und starten.
 * Fehlende States werden angelegt, vorhandene Namen und Rollen überschrieben. Aktiv lassen (für sauna.reachable).
 ***************************************************************/
const PREFIX = 'mqtt.0.sauna.';
const ORDNER = {
  "status": "Status der Sauna",
  "climate": "Temperatur und Feuchte",
  "timer": "Restzeit und Timer",
  "output": "Ausgänge der Leistungseinheit",
  "safety": "Sicherheitsrelevante Zustände",
  "system": "Angaben zum Gerät",
  "cmd": "Befehle an die Sauna",
  "in": "Eingänge für die Sauna (Sensorwerte aus ioBroker)"
};
const OBJEKTE = {
  "online": {
    "name": "Erreichbarkeit",
    "desc": "online, solange die Sauna am Broker hängt; offline bei Abbruch (Last Will, retained)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "online": "Online",
      "offline": "Offline"
    }
  },
  "result": {
    "name": "Ergebnis letzter Befehl",
    "desc": "Antwort auf den letzten Befehl als BEFEHL:ERGEBNIS, z. B. START:OK oder START:DOOR_OPEN (nicht retained)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "status.state": {
    "name": "Zustand",
    "desc": "Betriebszustand der Steuerung",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "OFF": "Aus",
      "WAITING_FOR_VENTILATION": "Wartet auf Lüftung",
      "HEATING_UP": "Heizt auf",
      "READY": "Betriebsbereit",
      "VENTILATING_REHEATING": "Lüftet und heizt nach"
    },
    "influx": true
  },
  "status.program": {
    "name": "Programm",
    "desc": "Laufendes Programm",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "NONE": "Keines",
      "HOT": "Heiß",
      "HUMID": "Feucht",
      "CUSTOM": "Frei"
    },
    "influx": true
  },
  "status.ventilation_pending": {
    "name": "Lüftung offen",
    "desc": "true: Sauna wurde benutzt und noch nicht gelüftet (übersteht Neustart)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false
  },
  "status.sync": {
    "name": "Abgleich mit Leistungseinheit",
    "desc": "OK: die Leistungseinheit hat den letzten Befehl umgesetzt, PENDING: sie setzt ihn noch um (Ofen, Verdampfer, Lüften; Display und Web blinken), FAULT: sie setzt ihn nach 45 s nicht um. Nur im Schreibmodus (LIVE), sonst immer OK. Für Meldungen (READY, Ansage) auf OK warten",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "OK": "im Soll",
      "PENDING": "wird umgesetzt",
      "FAULT": "nicht umgesetzt"
    }
  },
  "status.plant": {
    "name": "Betriebsart",
    "desc": "LIVE: Schreibmodus aktiv (ESP steuert die LE), OBSERVATION: nur Beobachtung am echten Bus, SIM: Simulation",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "climate.temperature_actual": {
    "name": "Temperatur Ist",
    "desc": "Gemessene Temperatur, bei ungültigem Wert keine Nachricht (alter Wert bleibt), höchstens alle 10 s",
    "type": "number",
    "role": "value.temperature",
    "read": true,
    "write": false,
    "unit": "°C",
    "influx": true
  },
  "climate.humidity_actual": {
    "name": "Feuchte Ist",
    "desc": "Gemessene Feuchte, bei ungültigem Wert keine Nachricht (alter Wert bleibt), höchstens alle 10 s",
    "type": "number",
    "role": "value.humidity",
    "read": true,
    "write": false,
    "unit": "%",
    "influx": true
  },
  "climate.temperature_target": {
    "name": "Temperatur Soll",
    "desc": "Zieltemperatur des laufenden Programms, 0 wenn aus",
    "type": "number",
    "role": "value.temperature",
    "read": true,
    "write": false,
    "unit": "°C",
    "influx": true
  },
  "climate.humidity_target": {
    "name": "Feuchte Soll",
    "desc": "Zielfeuchte des laufenden Programms, 0 = keine Feuchte",
    "type": "number",
    "role": "value.humidity",
    "read": true,
    "write": false,
    "unit": "%",
    "influx": true
  },
  "timer.kind": {
    "name": "Timer-Art",
    "desc": "Was der Timer gerade zählt",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "NONE": "Kein Timer",
      "RUNTIME": "Programmlaufzeit",
      "WAIT_TIMER": "Wartezeit vor dem Lüften",
      "VENTILATION": "Lüftdauer"
    }
  },
  "timer.remaining_seconds": {
    "name": "Restzeit in Sekunden",
    "desc": "Restzeit des Timers (Art siehe timer.kind), 0 wenn aus, höchstens alle 10 s",
    "type": "number",
    "role": "value",
    "read": true,
    "write": false,
    "unit": "s"
  },
  "timer.remaining_time": {
    "name": "Restzeit",
    "desc": "Restzeit als H:MM zur Anzeige, -- wenn aus (leere Werte würde ioBroker als NaN zeigen)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "status.eta_model": {
    "name": "Vorhersage-Modell aktiv",
    "desc": "true: Heizmodell für die Vorhersage \"bereit ca.\" ist eingeschaltet (cmd.eta_model); erst dann gelten timer.eta_minutes und status.ready_at",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false,
    "influx": true
  },
  "status.ready_at": {
    "name": "Bereit um",
    "desc": "Voraussichtliche Uhrzeit HH:MM, zu der das Aufheizen abgeschlossen ist; -- ohne Prognose, ohne aktives Modell oder ohne Uhrzeit (SNTP)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "timer.eta_minutes": {
    "name": "Bereit in",
    "desc": "Prognose des Heizmodells: Minuten bis das Aufheizen abgeschlossen ist (Temperatur und bei Feucht die Feuchte), 0 ohne Prognose oder ohne aktives Modell; höchstens alle 30 s",
    "type": "number",
    "role": "value",
    "read": true,
    "write": false,
    "unit": "min",
    "influx": true
  },
  "schedule.enabled": {
    "name": "Zeitstart scharf",
    "desc": "true: Zeitstart ist scharf (einmalig; nach Start oder Verfall false)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false
  },
  "schedule.time": {
    "name": "Zeitstart Zielzeit",
    "desc": "Zielzeit HH:MM, zu der die Sauna bereit sein soll",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "schedule.program": {
    "name": "Zeitstart Programm",
    "desc": "Programm des Zeitstarts",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "HOT": "Heiß",
      "HUMID": "Feucht"
    }
  },
  "schedule.start_at": {
    "name": "Zeitstart Startzeit",
    "desc": "Errechnete Startzeit HH:MM (Zielzeit minus Heizprognose, höchstens einmal je Minute); -- wenn nicht scharf",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "schedule.auto_started": {
    "name": "Zeitstart hat gestartet",
    "desc": "true: das laufende Programm hat der Zeitstart gestartet (fällt mit dem Programmende; für eine Benachrichtigung auf true reagieren)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false
  },
  "schedule.result": {
    "name": "Zeitstart Ergebnis",
    "desc": "Ergebnis des letzten Versuchs; EXPIRED_*: der Start ist ausgefallen und der Zeitstart schaltet sich aus (kein Nachholen)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false,
    "states": {
      "NONE": "Kein Ergebnis",
      "STARTED": "Gestartet",
      "EXPIRED_STATE": "Verfallen: Sauna lief schon",
      "EXPIRED_DOOR": "Verfallen: Tür offen",
      "EXPIRED_WATER": "Verfallen: Wasser leer",
      "EXPIRED_BUS": "Verfallen: Bus ausgefallen",
      "EXPIRED_VALUE": "Verfallen: Wert unzulässig"
    }
  },
  "output.heater": {
    "name": "Ofen",
    "desc": "Ofen-Schaltbit der Leistungseinheit (Befehl an; nicht das Heizbit, das beim Regeln auf Soll abfällt)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false,
    "influx": true
  },
  "output.steamer": {
    "name": "Verdampfer",
    "desc": "Verdampfer-Schaltbit der Leistungseinheit (nicht das Heizbit)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false,
    "influx": true
  },
  "output.fan": {
    "name": "Lüfter",
    "desc": "Lüfter an",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false,
    "influx": true
  },
  "output.light": {
    "name": "Licht",
    "desc": "Saunalicht an (Ausgang der Leistungseinheit)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false,
    "influx": true
  },
  "safety.door_open": {
    "name": "Tür offen",
    "desc": "true: Tür offen, false: zu, null: kein Türsensor oder Zustand unbekannt (in.door zu lange nicht gekommen oder unknown). Fernstart (MQTT, Web) wird bei offen und unbekannt abgelehnt, das Display nicht",
    "type": "boolean",
    "role": "sensor.door",
    "read": true,
    "write": false,
    "storage": "Number",
    "influx": true
  },
  "safety.water_empty": {
    "name": "Wasser leer",
    "desc": "true: Wassertank leer, Feuchtebetrieb gesperrt",
    "type": "boolean",
    "role": "indicator.alarm",
    "read": true,
    "write": false,
    "influx": true
  },
  "safety.idle_shutdown": {
    "name": "Leerlauf-Abschaltung",
    "desc": "true: die Sauna hat sich selbst ausgeschaltet, weil im Fenster von Start + 10 min bis Bereit + 30 min niemand die Tür geöffnet hat (braucht Türsensor); false beim nächsten Start (für eine Benachrichtigung auf true reagieren)",
    "type": "boolean",
    "role": "indicator",
    "read": true,
    "write": false
  },
  "safety.bus_ok": {
    "name": "Bus in Ordnung",
    "desc": "false: keine frischen Daten von der Leistungseinheit, Start gesperrt",
    "type": "boolean",
    "role": "indicator.reachable",
    "read": true,
    "write": false
  },
  "system.ip_address": {
    "name": "IP-Adresse",
    "desc": "Letzte bekannte IP-Adresse der Sauna (retained: bleibt nach Offline stehen; ob die Sauna erreichbar ist, zeigt online)",
    "type": "string",
    "role": "info.ip",
    "read": true,
    "write": false
  },
  "system.firmware_version": {
    "name": "Firmware",
    "desc": "Stand der Firmware (kurzer Commit-Hash, * = mit lokalen Änderungen gebaut)",
    "type": "string",
    "role": "info.firmware",
    "read": true,
    "write": false
  },
  "system.chip_temperature": {
    "name": "Chip-Temperatur",
    "desc": "Temperatur des ESP32 (interner Sensor, geglättet, nach Kalibrierung mit cmd.calibrate_chip_temp), höchstens alle 30 s; ohne gültige Messung keine Nachricht",
    "type": "number",
    "role": "value.temperature",
    "read": true,
    "write": false,
    "unit": "°C",
    "influx": true
  },
  "system.chip_overheat": {
    "name": "ESP32 überhitzt",
    "desc": "true ab 70 °C Chip-Temperatur, false wieder unter 65 °C (Hysterese); sofort bei Änderung",
    "type": "boolean",
    "role": "indicator.alarm",
    "read": true,
    "write": false,
    "influx": true
  },
  "system.reset_reason": {
    "name": "Neustart-Grund",
    "desc": "Grund des letzten ESP32-Neustarts: POWERON, SW, PANIC, INT_WDT, TASK_WDT, WDT, BROWNOUT, EXT, DEEPSLEEP, SDIO, UNKNOWN (retained; wird nach jedem Neustart und jeder MQTT-Verbindung neu gesendet; alles außer POWERON und SW ist eine Störung)",
    "type": "string",
    "role": "text",
    "read": true,
    "write": false
  },
  "system.heap_min": {
    "name": "Heap Minimum",
    "desc": "Kleinster freier Heap seit dem Start (Tiefstwert), höchstens alle 60 s; fällt der Wert dauerhaft, droht ein Speicherengpass",
    "type": "number",
    "role": "value",
    "read": true,
    "write": false,
    "unit": "B",
    "influx": true
  },
  "system.heap_block_min": {
    "name": "Heap größter Block Minimum",
    "desc": "Kleinster größter zusammenhängender Heap-Block seit 30 s nach dem Start (Zerstückelung), höchstens alle 60 s; erst nach 30 s Laufzeit gesendet",
    "type": "number",
    "role": "value",
    "read": true,
    "write": false,
    "unit": "B",
    "influx": true
  },
  "system.stack_min": {
    "name": "Stack-Reserve Minimum",
    "desc": "Kleinste freie Stack-Reserve aller Tasks (bus, control, ui, net) seit dem Start, höchstens alle 60 s; unter 1000 B Stack der betroffenen Task vergrößern (Details in /state diag.stack_frei)",
    "type": "number",
    "role": "value",
    "read": true,
    "write": false,
    "unit": "B",
    "influx": true
  },
  "cmd.start_hot": {
    "name": "Start Heiß",
    "desc": "true: Festprogramm Heiß starten (Werte aus der Konfiguration)",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.start_humid": {
    "name": "Start Feucht",
    "desc": "true: Festprogramm Feucht starten (Werte aus der Konfiguration)",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.start_custom": {
    "name": "Start Frei",
    "desc": "Freies Programm als JSON, alle drei Felder Pflicht; humidity 0 = nur Ofen",
    "type": "string",
    "role": "json",
    "read": false,
    "write": true
  },
  "cmd.stop": {
    "name": "Ausschalten",
    "desc": "true: ausschalten (in der Lüftung: abbrechen)",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.ventilate_now": {
    "name": "Jetzt lüften",
    "desc": "true: Lüften sofort starten (aus Aus oder Wartezeit)",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.skip_ventilation": {
    "name": "Lüften überspringen",
    "desc": "true: Wartezeit beenden ohne zu lüften",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.cancel_ventilation": {
    "name": "Lüften abbrechen",
    "desc": "true: laufende Lüftung abbrechen",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.water_refilled": {
    "name": "Wasser aufgefüllt",
    "desc": "true: Wasserbehälter ist wieder gefüllt (hebt die Wasserwarnung auf, die Feuchte läuft neu an; ohne Warnung WRONG_STATE)",
    "type": "boolean",
    "role": "button",
    "read": false,
    "write": true
  },
  "cmd.light": {
    "name": "Licht schalten",
    "desc": "true: Saunalicht an, false: aus",
    "type": "boolean",
    "role": "switch",
    "read": false,
    "write": true
  },
  "cmd.eta_model": {
    "name": "Vorhersage-Modell",
    "desc": "true: Heizmodell für die Vorhersage einschalten, false: aus (bleibt nach Neustart erhalten)",
    "type": "boolean",
    "role": "switch",
    "read": false,
    "write": true
  },
  "cmd.schedule_enabled": {
    "name": "Zeitstart scharf",
    "desc": "true: Zeitstart scharf schalten (einmalig, startet bei bereits laufendem Zeitfenster sofort), false: aus",
    "type": "boolean",
    "role": "switch",
    "read": false,
    "write": true
  },
  "cmd.schedule_time": {
    "name": "Zeitstart Zielzeit",
    "desc": "Zielzeit \"bereit um\" als HH:MM (24 h)",
    "type": "string",
    "role": "text",
    "read": false,
    "write": true
  },
  "cmd.schedule_program": {
    "name": "Zeitstart Programm",
    "desc": "HOT (Heiß) oder HUMID (Feucht)",
    "type": "string",
    "role": "text",
    "read": false,
    "write": true,
    "states": {
      "HOT": "Heiß",
      "HUMID": "Feucht"
    }
  },
  "cmd.set_remaining_minutes": {
    "name": "Restzeit setzen",
    "desc": "Restzeit des laufenden Programms in Minuten (ganze Zahl, mindestens 1)",
    "type": "number",
    "role": "level",
    "read": false,
    "write": true,
    "unit": "min"
  },
  "cmd.set_temperature": {
    "name": "Temperatur Soll setzen",
    "desc": "Zieltemperatur im laufenden Betrieb; Temperatur + Feuchte darf 140 nicht überschreiten (kein automatisches Anpassen)",
    "type": "number",
    "role": "level.temperature",
    "read": false,
    "write": true,
    "unit": "°C"
  },
  "cmd.set_humidity": {
    "name": "Feuchte Soll setzen",
    "desc": "Zielfeuchte im laufenden Betrieb; bei Heiß nicht möglich, bei Feucht nicht 0; Temperatur + Feuchte darf 140 nicht überschreiten",
    "type": "number",
    "role": "level.humidity",
    "read": false,
    "write": true,
    "unit": "%"
  },
  "cmd.calibrate_chip_temp": {
    "name": "Chip-Temperatur kalibrieren",
    "desc": "Tatsächliche Chip-Temperatur in °C (z. B. Raumtemperatur kurz nach dem Start, wenn der ESP lange stromlos war); setzt den Offset des Sensors, bleibt nach Neustart erhalten. Antwort CALIBRATE_CHIP_TEMP:OK oder :INVALID",
    "type": "number",
    "role": "level.temperature",
    "read": false,
    "write": true,
    "unit": "°C"
  },
  "in.door": {
    "name": "Türsensor (Eingang)",
    "desc": "Türzustand aus ioBroker: closed, open oder unknown (HmIP UNREACH). Bei jeder Änderung und alle 60 s senden; nach 180 s ohne Nachricht gilt die Tür als unbekannt. Retained Nachrichten ignoriert die Firmware",
    "type": "string",
    "role": "text",
    "read": false,
    "write": true,
    "states": {
      "closed": "Tür zu",
      "open": "Tür offen",
      "unknown": "Sensor nicht erreichbar"
    }
  }
};

// InfluxDB-Logging: Datenpunkte mit influx=true werden in der Instanz INFLUX aufgezeichnet, sofern es sie gibt.
// Nur wenn dort noch nichts eingestellt ist (eigene Einstellungen in der Admin-Oberfläche bleiben erhalten); nur bei Änderung, dazu mindestens alle 60 s ein Punkt.
const INFLUX = 'influxdb.0';   // wird nur genutzt, wenn die Instanz existiert
const INFLUX_AN = { enabled: true, storageType: '', aliasId: '', debounceTime: 0, blockTime: 0, changesOnly: true, changesRelogInterval: 60, changesMinDelta: 0,
  ignoreBelowNumber: '', disableSkippedValueLogging: false, enableDebugLogs: false, debounce: 1000 };

// online (Text, Last Will der Sauna) zusätzlich als boolean, für indicator.reachable
async function erreichbar() {
  const s = await getStateAsync(PREFIX + 'online');
  if (s) await setStateAsync(PREFIX + 'reachable', s.val === 'online', true);
}

async function ergaenze(id, common, influxDa) {
  const { influx, storage, ...rest } = common;
  let obj = await getObjectAsync(id);
  if (!obj) {
    obj = { type: 'state', common: rest, native: { topic: id.split('.').slice(2).join('/') } };   // ohne Instanz (mqtt.N)
    await setObjectAsync(id, obj);
  }
  // storage: Text "null" (Zustand unbekannt) verwirft der InfluxDB-Adapter so, statt an einem Typkonflikt zu scheitern
  const alt = obj.common && obj.common.custom && obj.common.custom[INFLUX];
  if (influxDa && influx && (!alt || (storage && !alt.storageType))) rest.custom = { [INFLUX]: { ...(alt || INFLUX_AN), storageType: storage || '' } };
  await extendObjectAsync(id, { common: rest });
}

async function beschreiben() {
  try {
    const influxDa = !!(await getObjectAsync('system.adapter.' + INFLUX));
    for (const [id, common] of Object.entries(OBJEKTE)) await ergaenze(PREFIX + id, common, influxDa);
    for (const [id, name] of Object.entries(ORDNER)) {
      if (await getObjectAsync(PREFIX + id)) await extendObjectAsync(PREFIX + id, { common: { name } });
      else await setObjectAsync(PREFIX + id, { type: 'folder', common: { name }, native: {} });
    }
    log('[Sauna_MQTT_Objekte] ' + Object.keys(OBJEKTE).length + ' States beschrieben');
  } catch (e) { log('[Sauna_MQTT_Objekte] Lauf fehlgeschlagen: ' + e, 'warn'); }
}

async function start() {
  try {
    if (!(await getObjectAsync(PREFIX + 'reachable'))) await setObjectAsync(PREFIX + 'reachable', { type: 'state',
      common: { name: 'Erreichbar', desc: 'true, solange online = online', type: 'boolean', role: 'indicator.reachable', read: true, write: false }, native: {} });
    on({ id: PREFIX + 'online', change: 'any' }, () => erreichbar().catch((e) => log('[Sauna_MQTT_Objekte] reachable: ' + e, 'warn')));
    await erreichbar();
  } catch (e) { log('[Sauna_MQTT_Objekte] reachable nicht angelegt: ' + e, 'warn'); }
}

beschreiben().then(start);
