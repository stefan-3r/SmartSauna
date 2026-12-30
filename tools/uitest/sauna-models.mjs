// Beispiel-Modelle im Format von GET /ui (platform/esp32/ui_json.cpp). Gemeinsam für Render-Test und Vorschau.
export const BASE = {
  screen: 'HOME', state: 'AUS', modus: 'KEINS', istT: '26', istH: '44', sollT: '', sollH: '', rest: '', gesamt: '', restSek: 0,
  heissInfo: '90 °C · 3:00 h', feuchtInfo: '55 °C · 75 % · 3:00 h',
  zeigeH: false, ziele: false, bT: 0, bH: 0, bZ: 0, veraltet: false, ung: false, feuchtGesperrt: false,
  lampe: true, licht: false, bus: false, wasser: false, tuer: false, wlan: true, mqtt: true, mqttAn: true, focus: -1, empf: 0, title: '', start: false, items: [],
  dlg: { l: '', v: '', f: 0, c: 'SCHWARZ' }, msg: '', light: 100, plant: 'OBSERVATION', rw: true, dev: true,
};
const info = (rows) => rows.map(([l, v, k]) => ({ l, v, e: false, k }));
const m = (o) => ({ ...BASE, ...o });
const liste = (title, items, extra = {}) => m({ screen: 'WERT_LISTE', title, items: items.map(([l, v]) => ({ l, v, e: true })), ...extra });
export const SCENARIOS = {
  'AUS': m({}),
  'AUS mit Licht an': m({ licht: true }),
  'Licht, Zeitstart, Kindersicherung, Abgleich': m({ licht: true, zeit: '18:00', zeitP: 2, kisi: true, sync: 1 }),
  'Licht, AUFHEIZEN mit Kindersicherung und Abgleich': m({ licht: true, kisi: true, sync: 1, state: 'AUFHEIZEN', modus: 'TROPFEN', istT: '48', istH: '31', sollT: '55', sollH: '75', zeigeH: true, ziele: true, bT: 80, bH: 42, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90 }),
  'AUS nach Heiß (Feucht empfohlen)': m({ empf: 2 }),
  'AUS nach Feucht (Heiß empfohlen)': m({ empf: 1 }),
  'AUS mit Zeitstart': m({ zeit: '18:00', zeitP: 2 }),
  'AUS mit Zeitstart Heiß': m({ zeit: '06:30', zeitP: 1 }),
  'WARTET_AUF_LÜFTUNG': m({ state: 'WARTET_AUF_LUEFTUNG', ung: true, rest: '0:38', gesamt: '1:00', restSek: 2280, bZ: 63 }),
  'AUFHEIZEN Feucht': m({ state: 'AUFHEIZEN', modus: 'TROPFEN', istT: '48', istH: '31', sollT: '55', sollH: '75', zeigeH: true, hO: true, hV: true, ziele: true, bT: 80, bH: 42, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90 }),
  'BETRIEBSBEREIT Feucht': m({ state: 'BETRIEBSBEREIT', modus: 'TROPFEN', istT: '56', istH: '74', sollT: '55', sollH: '75', zeigeH: true, ziele: true, rest: '2:12', gesamt: '3:00', restSek: 7920, bZ: 73 }),
  'AUFHEIZEN Feucht mit Prognose': m({ state: 'AUFHEIZEN', modus: 'TROPFEN', istT: '48', istH: '31', sollT: '55', sollH: '75', zeigeH: true, hO: true, hV: true, ziele: true, bT: 80, bH: 42, rest: '0:23', gesamt: '3:00', restSek: 9660, bZ: 70, etaAnzeige: true, etaMin: 23 }),
  'AUFHEIZEN Heiß': m({ state: 'AUFHEIZEN', modus: 'FLAMME', istT: '72', istH: '9', sollT: '90', hO: true, ziele: true, bT: 78, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90 }),
  'BETRIEBSBEREIT Heiß': m({ state: 'BETRIEBSBEREIT', modus: 'FLAMME', istT: '91', istH: '7', sollT: '90', ziele: true, rest: '2:12', gesamt: '3:00', restSek: 7920, bZ: 73 }),
  'LÜFTEN_NACHHEIZEN': m({ state: 'LUEFTEN_NACHHEIZEN', modus: 'LUEFTER', istT: '52', rest: '0:38', gesamt: '0:45', restSek: 2280, bZ: 85 }),
  'Störung (Bus weg)': m({ state: 'AUFHEIZEN', modus: 'FLAMME', istT: '--', istH: '--', sollT: '90', ziele: true, bus: true, veraltet: true, rest: '2:30', gesamt: '3:00', restSek: 9000, bZ: 83 }),
  'Wasser leer + Meldung': m({ wasser: true, feuchtGesperrt: true, msg: 'Verdampfer nachfüllen' }),
  'Tür offen (Meldung)': m({ msg: 'Tür offen' }),
  'Tür offen (Symbol)': m({ tuer: true }),
  'Abgleich: AUFHEIZEN Heiß, LE setzt um (Licht blinkt)': m({ state: 'AUFHEIZEN', modus: 'FLAMME', istT: '72', istH: '9', sollT: '90', hO: true, ziele: true, bT: 78, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90, sync: 1 }),
  'Abgleich: AUFHEIZEN Feucht, LE setzt um': m({ state: 'AUFHEIZEN', modus: 'TROPFEN', istT: '48', istH: '31', sollT: '55', sollH: '75', zeigeH: true, hO: true, hV: true, ziele: true, bT: 80, bH: 42, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90, sync: 1 }),
  'Abgleich: AUS, LE schaltet noch ab': m({ sync: 1 }),
  'Abgleich: LÜFTEN, LE setzt um': m({ state: 'LUEFTEN_NACHHEIZEN', modus: 'LUEFTER', istT: '52', rest: '0:38', gesamt: '0:45', restSek: 2280, bZ: 85, sync: 1 }),
  'Abgleich: Störung (LE setzt nicht um, Dauerlicht rot)': m({ state: 'AUFHEIZEN', modus: 'FLAMME', istT: '72', istH: '9', sollT: '90', hO: true, ziele: true, bT: 78, rest: '2:41', gesamt: '3:00', restSek: 9660, bZ: 90, sync: 2 }),
  'Abgleich: AUS mit Wasser und Tür': m({ sync: 1, wasser: true, tuer: true, feuchtGesperrt: true }),
  'WLAN und MQTT getrennt': m({ wlan: false, mqtt: false }),
  'MQTT nicht aktiv': m({ mqttAn: false }),
  'Wasser leer + Tür offen + WLAN getrennt': m({ wasser: true, tuer: true, wlan: false, feuchtGesperrt: true }),
  'Info mit Fokus WLAN': m({ screen: 'INFO', title: 'Info', focus: 3, wlan: false, items: info([['Bus', 'ok', 0], ['Wasser', 'ok', 0], ['Tür', 'kein Sensor', 0], ['WLAN', 'getrennt', 0], ['IP-Adresse', '-', 0], ['MQTT', 'verbunden', 0], ['Firmware', '403c54d', 0]]) }),
  'Programm wählen': m({ screen: 'PROGRAMM_WAHL', title: 'Programm', items: [['Heiß', '90 °C'], ['Feucht', '55 °C 75 %'], ['Frei starten', '']].map(([l, v]) => ({ l, v, e: true })) }),
  'Menü (Aus)': m({ screen: 'MENU', title: 'Menü', items: [['Programm', '', true], ['Jetzt lüften', '', true], ['System', '', true], ['Info', '', true]].map(([l, v, e]) => ({ l, v, e })) }),
  'Menü (Betrieb)': m({ screen: 'MENU', title: 'Menü', state: 'BETRIEBSBEREIT', modus: 'TROPFEN', items: [['Programm', 'Feucht', true], ['Jetzt lüften', '', false], ['System', '', true], ['Info', '', true]].map(([l, v, e]) => ({ l, v, e })) }),
  'Menü (Lüften)': m({ screen: 'MENU', title: 'Menü', state: 'LUEFTEN_NACHHEIZEN', modus: 'LUEFTER', items: [['Programm', '', true], ['Lüften abbrechen', '', true], ['System', '', true], ['Info', '', true]].map(([l, v, e]) => ({ l, v, e })) }),
  'Menü mit Wasserwarnung': m({ screen: 'MENU', title: 'Menü', wasser: true, items: [['Wasser aufgefüllt', '', true, 1], ['Programm', '', true, 0], ['Jetzt lüften', '', true, 0], ['System', '', true, 0], ['Info', '', true, 0]].map(([l, v, e, k]) => ({ l, v, e, k })) }),
  'Heiß: Wert wählen': liste('Heiß', [['Temperatur', '90 °C'], ['Laufzeit', '3:00']]),
  'Feucht: Wert wählen': liste('Feucht', [['Temperatur', '55 °C'], ['Feuchte', '75 %'], ['Laufzeit', '3:00']]),
  'Wert ändern: Temperatur': m({ screen: 'WERT_DIALOG', dlg: { l: 'Temperatur', v: '60 °C', f: 62, c: 'ORANGE' } }),
  'Wert ändern: Feuchte': m({ screen: 'WERT_DIALOG', dlg: { l: 'Feuchte', v: '70 %', f: 66, c: 'BLAU' } }),
  'Wert ändern: Laufzeit': m({ screen: 'WERT_DIALOG', dlg: { l: 'Laufzeit', v: '3:00', f: 25, c: 'SCHWARZ' } }),
  'Frei starten': liste('Frei starten', [['Temperatur', '75 °C'], ['Feuchte', 'aus'], ['Laufzeit', '2:00']], { start: true }),
  'Im Betrieb (Zahnrad)': liste('Aktueller Gang', [['Temperatur', '55 °C'], ['Feuchte', '75 %'], ['Restzeit', '2:12']], { state: 'BETRIEBSBEREIT', modus: 'TROPFEN' }),
  'System': m({ screen: 'SYSTEM_LISTE', title: 'System', items: [['Lüften nach', '1:00'], ['Lüftdauer', '0:45'], ['Nachheizen', '40 °C'], ['Lichtautomatik', '10 min'], ['Display aus', '120 s'], ['Hell normal', '100 %'], ['Hell gedimmt', '20 %']].map(([l, v]) => ({ l, v, e: true, id: l == 'Lichtautomatik' ? 'LIGHT_AFTER' : undefined })).concat([{ l: 'Kindersicherung', v: 'Ein', e: true, t: 1 }, { l: 'Neustart', v: '', e: true, k: 0, t: 4 }]), kisi: true }),
  'Kindersicherung: Code eingeben': m({ screen: 'PIN', title: 'Code eingeben', dlg: { l: 'Kindersicherung', v: '', f: 0, c: 'SCHWARZ' }, pinN: 2, pinF: false, sperre: 0, kisi: true }),
  'Kindersicherung: falscher Code': m({ screen: 'PIN', title: 'Code eingeben', dlg: { l: 'Falscher Code', v: '', f: 0, c: 'SCHWARZ' }, pinN: 0, pinF: true, sperre: 0, kisi: true }),
  'Kindersicherung: gesperrt': m({ screen: 'PIN', title: 'Code eingeben', dlg: { l: 'Falscher Code', v: '', f: 0, c: 'SCHWARZ' }, pinN: 0, pinF: true, sperre: 277, kisi: true }),
  'System: Neustart scharf': m({ screen: 'SYSTEM_LISTE', title: 'System', items: [['Lüften nach', '1:00'], ['Hell gedimmt', '20 %']].map(([l, v]) => ({ l, v, e: true })).concat([{ l: 'Neustart', v: '', e: true, k: 1, t: 4 }]) }),
  'Info': m({ screen: 'INFO', title: 'Info', items: info([['Bus', 'ok', 0], ['Wasser', 'ok', 0], ['Tür', 'kein Sensor', 0], ['WLAN', 'verbunden', 0], ['IP-Adresse', '192.0.2.57', 0], ['MQTT', 'verbunden', 0], ['Firmware', '403c54d', 0]]) }),
  'Info mit Störung und Wasser leer': m({ screen: 'INFO', title: 'Info', bus: true, wasser: true, items: info([['Bus', 'keine Antwort', 2], ['Wasser', 'leer', 1], ['Tür', 'zu', 0], ['WLAN', 'verbunden', 0], ['IP-Adresse', '192.0.2.57', 0], ['MQTT', 'verbunden', 0], ['Firmware', '403c54d*', 0]]) }),
  'Zeitstart': m({ screen: 'ZEITSTART', title: 'Zeitstart', items: [['Aktiv', 'Ein', 1], ['Programm', 'Feucht', 3], ['Fertig um', '06:30', 0], ['Start ca.', '05:55', 2], ['Zuletzt', 'verf.: Tür', 2]].map(([l, v, t]) => ({ l, v, e: true, t })) }),
  'Zeitstart: Uhrzeit': m({ screen: 'ZEIT_DIALOG', title: 'Fertig um', dlg: { l: 'Fertig um', v: '06:30', f: 0, c: 'SCHWARZ' } }),
  'System mit Störung (Zurück erreichbar)': m({ screen: 'SYSTEM_LISTE', title: 'System', bus: true, items: [['Lüften nach', '1:00'], ['Info', '']].map(([l, v]) => ({ l, v, e: true })) }),
};

// Zeilen-ID und Auswahl wie ui_controller.cpp, aus den deutschen Beschriftungen der Szenarien
const IDS = {'Heiß':'HOT','Standard':'HOT','Feucht':'HUMID','Frei starten':'FREE','Jetzt lüften':'VENT_NOW','Lüften abbrechen':'VENT_ABORT','Programm':'PROGRAM','Zeitstart':'TIMER','Fertig um':'READY_AT','System':'SYSTEM','Info':'INFO','Wasser aufgefüllt':'WATER_FILLED','Temperatur':'TEMP','Feuchte':'HUMIDITY','Laufzeit':'DURATION','Restzeit':'REMAINING','Lüften nach':'VENT_AFTER','Lüftdauer':'VENT_DURATION','Nachheizen':'AFTERHEAT','Display aus':'SLEEP_AFTER','Uhr bei aus':'CLOCK_OFF','Hell normal':'BRIGHT_NORMAL','Hell gedimmt':'BRIGHT_DIM','Neustart':'RESTART','Kindersicherung':'CHILD_LOCK'};
for (const sc of Object.values(SCENARIOS))
  sc.items = sc.items.map((it) => ({ id: IDS[it.l] || 'NONE', s: it.t === 3 ? (it.v === 'Feucht' ? 2 : 1) : it.v === 'Ein' ? 1 : 0, ...it }));
