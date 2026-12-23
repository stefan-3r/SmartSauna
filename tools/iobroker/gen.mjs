// Erzeugt aus objekte.json (einzige Quelle) die Objekttabelle in docs/de/mqtt.md und das ioBroker-Skript.
// Aufruf: node tools/iobroker/gen.mjs [--check] [--iob]
//   --check: nichts schreiben, Exit 1 bei Abweichung (auch gegen die Kopie in einem Skript-Repo, falls vorhanden)
//   --iob:   erzeugte Datei zusätzlich in ein eigenes ioBroker-Skript-Repo kopieren (Pfad: $IOBROKER_JS oder ../iobroker-js,
//            Zieldatei common/Haushalt/Sauna_MQTT_Objekte.js; InfluxDB-Instanz aus $INFLUX, Standard influxdb.0)
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const dir = dirname(fileURLToPath(import.meta.url));
const root = join(dir, '..', '..');
const check = process.argv.includes('--check');
const iobKopieren = process.argv.includes('--iob');
const src = JSON.parse(readFileSync(join(dir, 'objekte.json'), 'utf8'));
const alle = [...src.zustand, ...src.befehle];

const eingang = (o) => o.id.startsWith('cmd.') || o.id.startsWith('in.');
const topic = (o) => 'sauna/' + o.id.replaceAll('.', '/');
const esc = (s) => s.replaceAll('|', '\\|');
const werte = (o) => (o.states ? Object.entries(o.states).map(([k, v]) => `\`${k}\` = ${v}`).join(', ') : '');

function tabelle() {
  const kopf = '| Topic | Typ | Einheit | Name | Beschreibung |\n| --- | --- | --- | --- | --- |\n';
  const zeile = (o, extra) => `| \`${topic(o)}\` | ${o.type} | ${o.unit ?? ''} | ${o.name} | ${esc(o.desc)}${extra ? ' ' + esc(extra) : ''} |`;
  const zustand = src.zustand.map((o) => zeile(o, werte(o) && `Werte: ${werte(o)}.`)).join('\n');
  const befehle = src.befehle.map((o) => zeile(o, `Beispiel: \`${o.payload}\``)).join('\n');
  return `### Zustand (Firmware → Broker, retained)\n\n${kopf}${zustand}\n\n### Befehle und Eingänge (Broker → Firmware, nie retained)\n\n${kopf}${befehle}\n`;
}

function iobSkript() {
  const objs = alle.map((o) => {
    const common = { name: o.name, desc: o.desc, type: o.type, role: o.role, read: !eingang(o), write: eingang(o) };
    if (o.unit) common.unit = o.unit;
    if (o.states) common.states = o.states;
    if (o.influx) common.influx = true;   // wird im Skript zu custom.influxdb (nur falls dort noch nichts eingestellt ist)
    return [o.id, common];
  });
  return `/***************************************************************
 * Sauna_MQTT_Objekte: Namen, Beschreibungen, Einheiten und Rollen für mqtt.0.sauna.*
 * GENERIERT von tools/iobroker/gen.mjs aus tools/iobroker/objekte.json, hier nicht von Hand ändern
 * (Änderungen dort machen, danach 'node tools/iobroker/gen.mjs'). Vertrag und Broker-Einstellungen: docs/de/mqtt.md.
 * Einsatz: als Skript im JavaScript-Adapter anlegen; PREFIX an die eigene MQTT-Instanz anpassen.
 * Der MQTT-Adapter legt die States erst an, wenn die Sauna sie zum ersten Mal sendet und verliert Metadaten beim Löschen
 * des Objekts: darum werden fehlende States periodisch nachgezogen. Vorhandene Namen und Rollen werden überschrieben.
 ***************************************************************/
const PREFIX = 'mqtt.0.sauna.';
const ORDNER = ${JSON.stringify(Object.fromEntries(Object.entries(src.ordner)), null, 2)};
const OBJEKTE = ${JSON.stringify(Object.fromEntries(objs), null, 2)};

// InfluxDB-Logging: Datenpunkte mit influx=true werden in der Instanz INFLUX aufgezeichnet (leer = kein Logging).
// Nur wenn dort noch nichts eingestellt ist (eigene Einstellungen in der Admin-Oberfläche bleiben erhalten); nur bei Änderung, dazu mindestens alle 60 s ein Punkt.
const INFLUX = '';   // z. B. 'influxdb.0'
const INFLUX_AN = { enabled: true, storageType: '', aliasId: '', debounceTime: 0, blockTime: 0, changesOnly: true, changesRelogInterval: 60, changesMinDelta: 0,
  ignoreBelowNumber: '', disableSkippedValueLogging: false, enableDebugLogs: false, debounce: 1000 };

async function ergaenze(id, common) {
  const obj = await getObjectAsync(id);
  if (!obj) return false;
  const { influx, ...rest } = common;
  if (INFLUX && influx && !(obj.common && obj.common.custom && obj.common.custom[INFLUX])) rest.custom = { [INFLUX]: INFLUX_AN };
  await extendObjectAsync(id, { common: rest });
  return true;
}

let erster = true;
async function lauf() {
  let fehlt = 0;
  for (const [id, common] of Object.entries(OBJEKTE)) {
    if (!(await ergaenze(PREFIX + id, common))) { fehlt++; log('[Sauna_MQTT_Objekte] ' + id + ' existiert noch nicht', 'debug'); }
  }
  for (const [id, name] of Object.entries(ORDNER)) await ergaenze(PREFIX + id, { name });
  log('[Sauna_MQTT_Objekte] ' + (Object.keys(OBJEKTE).length - fehlt) + ' States beschrieben, ' + fehlt + ' noch nicht vorhanden', erster ? 'info' : 'debug');
  erster = false;
}

async function sicher() {
  try { await lauf(); } catch (e) { log('[Sauna_MQTT_Objekte] Lauf fehlgeschlagen: ' + e, 'warn'); }
}

sicher();
schedule('*/10 * * * *', sicher);   // zieht States nach, die erst später zum ersten Mal gesendet werden
`;
}

const mdPfad = join(root, 'docs', 'de', 'mqtt.md');
const A = '<!-- OBJEKTE:START -->';
const E = '<!-- OBJEKTE:ENDE -->';
const md = readFileSync(mdPfad, 'utf8');
const i = md.indexOf(A), j = md.indexOf(E);
if (i < 0 || j < i) { console.error('Marker in docs/de/mqtt.md fehlen'); process.exit(2); }
const mdNeu = md.slice(0, i + A.length) + '\n' + tabelle() + md.slice(j);
const iobPfad = join(dir, 'sauna-mqtt-objekte.js');
const iobNeu = iobSkript();
let iobAlt = ''; try { iobAlt = readFileSync(iobPfad, 'utf8'); } catch {}

const iobRepo = process.env.IOBROKER_JS ?? join(root, '..', 'iobroker-js');
const iobKopie = join(iobRepo, 'common', 'Haushalt', 'Sauna_MQTT_Objekte.js');
const iobLokal = iobNeu.replace(/^const INFLUX = '';.*$/m, `const INFLUX = '${process.env.INFLUX ?? 'influxdb.0'}';`);
const kopieDa = existsSync(iobKopie);
const kopieAlt = kopieDa ? readFileSync(iobKopie, 'utf8') : '';

if (check) {
  const ok = mdNeu === md && iobNeu === iobAlt;
  const kopieOk = !kopieDa || kopieAlt === iobLokal;
  console.log(ok ? 'aktuell' : 'ABWEICHUNG: node tools/iobroker/gen.mjs ausführen');
  if (!kopieDa) console.log('iobroker-js-Kopie nicht geprüft (Repo nicht gefunden, $IOBROKER_JS setzen)');
  else if (!kopieOk) console.log('ABWEICHUNG iobroker-js-Kopie: node tools/iobroker/gen.mjs --iob ausführen und dort committen/deployen');
  process.exit(ok && kopieOk ? 0 : 1);
}
writeFileSync(mdPfad, mdNeu);
writeFileSync(iobPfad, iobNeu);
console.log('geschrieben: docs/de/mqtt.md (Tabelle), tools/iobroker/sauna-mqtt-objekte.js');
if (iobKopieren) {
  if (!kopieDa) { console.error('iobroker-js-Repo nicht gefunden: ' + iobKopie); process.exit(2); }
  writeFileSync(iobKopie, iobLokal);
  console.log('kopiert nach ' + iobKopie + ' (dort committen und deployen)');
} else if (kopieDa && kopieAlt !== iobLokal) {
  console.log('ERINNERUNG: Kopie im iobroker-js-Repo ist veraltet, mit --iob aktualisieren.');
}
