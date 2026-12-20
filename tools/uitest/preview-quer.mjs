// Entwurf (Gehäusestudie): Hauptbildschirme im Querformat 480×320, ohne die Firmware anzufassen.
// Nutzt Stile, Symbole und Hilfsfunktionen der Sauna-Seite, ersetzt nur das Layout (Funktion renderQuer).
// Lauf: node tools/uitest/preview-quer.mjs   -> schreibt docs/UI/quer-vorschau.html
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';
import { extractSaunaHtml, extractScript } from './extract-sauna.mjs';
import { SCENARIOS } from './sauna-models.mjs';

const OUT = resolve(dirname(fileURLToPath(import.meta.url)), '../../docs/UI/quer-vorschau.html');
const html = extractSaunaHtml();
const H = new Function(`${extractScript(html)}\nreturn {I,esc,bar,modeLabel,track,zurueck,ZURUECK,ICON,OR,BL,info,liste,render};`)();
const { I, esc, bar, modeLabel, track, zurueck, ZURUECK, ICON, OR, BL } = H;

const CSS = `
body{display:block;padding:16px}.raster{display:flex;flex-wrap:wrap;gap:20px;justify-content:center}
figure{margin:0}figcaption{font:600 13px sans-serif;margin:0 0 4px;max-width:480px}.s{pointer-events:none}
.s.q{width:480px;height:320px;padding:46px 14px 12px;gap:8px}
.q .row{display:flex;gap:14px;flex:1;min-height:0}.q .col{flex:1;display:flex;flex-direction:column;justify-content:center;min-width:0}
.q .q-big{font-size:84px;font-weight:300;line-height:.95;letter-spacing:-3px}.q .q-mid{font-size:60px;font-weight:300;line-height:1;letter-spacing:-2px}
.q .q-rest{font-size:52px;font-weight:300;line-height:1;letter-spacing:-1px}.q .unit{font-size:.38em;font-weight:400;letter-spacing:0}
.q .kopf{display:flex;align-items:center;gap:6px;color:var(--grau);font-size:14px}.q .kopf .z{margin-left:auto}
.q .btn{height:100%}.q .lst.q2{display:grid;grid-template-columns:1fr 1fr;column-gap:22px;align-content:start;margin:0;padding:0;overflow:hidden}
.q .lst.q2 .zeile{min-height:44px}.q .unten{display:flex;gap:10px;align-items:center;height:46px;flex:none}
.q .unten .btn{height:46px;font-size:16px;padding:0 16px}
`;
const val = (cls, ic, w, v, st, u) => `<div class="val">${I(ic, 'ml', st)}<span class="${cls}${w}">${esc(v)}<span class="unit"> ${u}</span></span></div>`;
const aus = (k, txt, ic) => `<button class="btn small ghost" data-k="${k}" style="margin-left:auto;width:130px;height:46px">${ic}${txt}</button>`;
const zeit = (m, cls, sym) => `<div class="kopf">${I('timer', '', 'width:20px;height:20px')}Restzeit<span class="z">von ${esc(m.gesamt)} h</span></div><div class="${cls}">${esc(m.rest)}<span class="unit"> h</span></div>${track(m.bZ, 'var(--schwarz)', 1)}`;
const spalte = (kopf, ziel, wert, balken) => `<div class="col"><div class="kopf">${kopf}<span class="z">${ziel}</span></div>${wert}${balken}</div>`;

function homeQuer(m) {
  const s = m.state, v = m.veraltet ? ' stale' : '', h = bar(m, modeLabel(m), true);
  if (s === 'AUS') {
    const cap = (t) => `<span class="lbl" style="font-weight:400;font-size:16px">${esc(t)}</span>`;
    const b = (k, ic, t, c, dis) => `<button class="btn grow${dis ? ' dis' : ''}" data-k="${k}" style="flex-direction:column;gap:4px;font-size:30px;height:100%">${ic}${t}${cap(c)}</button>`;
    return h + `<div class="row">${b('heiss', I('flamme', 'xl', OR), 'Heiß', m.heissInfo)}${b('feucht', I('tropfen', 'xl', BL), 'Feucht', m.feuchtGesperrt ? 'Wasser leer' : m.feuchtInfo, m.feuchtGesperrt)}</div>`;
  }
  if (s === 'WARTET_AUF_LUEFTUNG') {
    return h + `<div class="row" style="flex:1.2">${['heiss|flamme|Heiß|' + OR, 'feucht|tropfen|Feucht|' + BL].map((x) => { const [k, ic, t, st] = x.split('|'); return `<button class="btn grow" data-k="${k}" style="font-size:28px;height:100%">${I(ic, 'l', st)}${t}</button>`; }).join('')}</div>` +
      `<div class="hint" style="display:flex;align-items:center;gap:14px"><div style="flex:1"><div class="t">${I('luefter')}Sauna ungelüftet</div><div style="font-size:15px;margin-top:4px">Lüften startet in ${Math.ceil(m.restSek / 60)} min</div></div>` +
      `<button class="btn small" data-k="lueften">Jetzt lüften</button><button class="btn small" style="background:transparent;border-color:rgba(0,0,0,.35);font-weight:400" data-k="skip">Überspringen</button></div>`;
  }
  const A = aus('aus', 'Aus', I('aus'));
  if (s === 'AUFHEIZEN') {
    const T = spalte(I('thermo', '', OR) + 'Temperatur', `Ziel ${esc(m.sollT)} °C`, val('q-big', 'thermo', v, m.istT, OR, '°C').replace(/<svg.*?<\/svg>/, ''), track(m.bT, 'var(--orange)'));
    const F = m.zeigeH ? spalte(I('tropfen', '', BL) + 'Feuchte', `Ziel ${esc(m.sollH)} %`, val('q-big', 'tropfen', v, m.istH, BL, '%').replace(/<svg.*?<\/svg>/, ''), track(m.bH, 'var(--blau)'))
      : `<div class="col"><div class="kopf">Feuchte</div><div class="q-mid${v}" style="color:var(--grau)">${esc(m.istH)}<span class="unit"> %</span></div></div>`;
    const R = `<div class="col">${zeit(m, 'q-rest' + v)}</div>`;
    return h + `<div class="row">${T}${m.zeigeH ? F : ''}${m.zeigeH ? '' : R}</div>` + (m.zeigeH ? `<div class="row" style="flex:.55;align-items:center"><div class="col" style="flex:1.4">${zeit(m, 'q-rest' + v).replace(/<div class="q-rest.*?<\/div>/, '')}</div><div class="col" style="flex:.5"><div class="q-rest${v}">${esc(m.rest)}<span class="unit"> h</span></div></div>${A}</div>` : `<div class="unten">${m.zeigeH ? '' : F}${A}</div>`);
  }
  if (s === 'BETRIEBSBEREIT') {
    const T = `<div class="col"><div class="kopf">${I('thermo', '', OR)}Temperatur<span class="z">Ziel ${esc(m.sollT)} °C</span></div><div class="q-mid${v}">${esc(m.istT)}<span class="unit"> °C</span></div></div>`;
    const F = m.zeigeH ? `<div class="col"><div class="kopf">${I('tropfen', '', BL)}Feuchte<span class="z">Ziel ${esc(m.sollH)} %</span></div><div class="q-mid${v}">${esc(m.istH)}<span class="unit"> %</span></div></div>`
      : `<div class="col"><div class="kopf">Feuchte</div><div class="q-mid${v}" style="color:var(--grau);font-size:44px">${esc(m.istH)}<span class="unit"> %</span></div></div>`;
    return h + `<div class="row"><div class="col" style="flex:.8">${T}<div style="height:10px"></div>${F}</div><div class="col" style="flex:1.2"><div class="kopf">${I('timer', '', 'width:20px;height:20px')}Restlaufzeit<span class="z">von ${esc(m.gesamt)} h</span></div><div class="huge${v}" style="font-size:84px">${esc(m.rest)}</div>${track(m.bZ, 'var(--schwarz)', 1)}</div></div><div class="unten">${A}</div>`;
  }
  if (s === 'LUEFTEN_NACHHEIZEN') {
    return h + `<div class="row" style="align-items:center"><div class="col" style="flex:.6;align-items:center">${I('luefter', '', 'width:110px;height:110px;stroke-width:1.5')}</div>` +
      `<div class="col"><div class="kopf">${I('timer', '', 'width:20px;height:20px')}Lüften<span class="z">von ${esc(m.gesamt)} h</span></div><div class="q-big${v}">${esc(m.rest)}</div>${track(m.bZ, 'var(--schwarz)', 1)}<div class="kopf" style="margin-top:10px">${I('thermo')}${esc(m.istT)} °C</div></div></div><div class="unten">${aus('abbrechen', 'Abbrechen', '')}</div>`;
  }
  return h;
}

function listeQuer(m) {
  let x = bar(m, zurueck(m.title), false, ZURUECK) + `<div class="lst kompakt q2" style="flex:1">`;
  m.items.forEach((it, i) => { const ic = ICON[it.l] || ['', '']; x += `<div class="zeile${it.e ? '' : ' dis'}" style="min-height:44px;font-size:18px">${ic[0] ? I(ic[0], '', ic[1]) : ''}${esc(it.l)}<span class="w" style="font-size:16px">${esc(it.v)}</span></div>`; });
  x += '</div>';
  return x + (m.start ? `<div class="unten"><button class="btn" data-k="start" style="margin-left:auto;width:200px;height:46px;font-size:20px">Starten</button></div>` : '');
}
function infoQuer(m) {
  const lv = ['', 'color:#7a5c00', 'color:var(--rot)'];
  return bar(m, zurueck('Info'), false, ZURUECK) + `<div class="lst kompakt q2" style="flex:1">` + m.items.map((it, i) => `<div class="zeile${m.focus === i ? ' fokus' : ''}" style="min-height:40px;font-size:16px">${esc(it.l)}<span class="w" style="font-size:15px;${lv[it.k] || ''}${it.k ? ';font-weight:600' : ''}">${esc(it.v)}</span></div>`).join('') + '</div>';
}
function dialogQuer(m) {
  const f = (+m.dlg.f || 0) * 4.901, fa = { ORANGE: 'var(--orange)', BLAU: 'var(--blau)', SCHWARZ: 'var(--schwarz)' }[m.dlg.c] || 'var(--schwarz)';
  const [zahl, einheit] = [m.dlg.v.split(' ')[0], m.dlg.v.split(' ').slice(1).join(' ')];
  return bar(m, zurueck(m.dlg.l), false, ZURUECK) + `<div class="row" style="align-items:center"><div style="position:relative;width:200px;height:200px;flex:none"><svg width="200" height="200" viewBox="0 0 240 240" style="position:absolute;inset:0;transform:rotate(135deg)">` +
    `<circle cx="120" cy="120" r="104" fill="none" stroke="#ececec" stroke-width="10" stroke-linecap="round" stroke-dasharray="490.1 653.5"/><circle cx="120" cy="120" r="104" fill="none" stroke="${fa}" stroke-width="10" stroke-linecap="round" stroke-dasharray="${f.toFixed(1)} 653.5"/></svg>` +
    `<div style="position:absolute;inset:0;display:flex;align-items:center;justify-content:center"><div class="xbig" style="font-size:${m.dlg.v.length > 6 ? 52 : 62}px">${esc(zahl)}<span class="unit"> ${esc(einheit)}</span></div></div></div>` +
    `<div class="col" style="gap:12px"><div style="display:flex;gap:12px"><div class="pm" style="flex:1;width:auto;height:88px">${I('minus')}</div><div class="pm" style="flex:1;width:auto;height:88px">${I('plus')}</div></div><button class="btn small" style="height:56px">Fertig</button></div></div>`;
}
function renderQuer(m) {
  const body = m.screen === 'HOME' ? homeQuer(m) : m.screen === 'WERT_DIALOG' ? dialogQuer(m) : m.screen === 'INFO' ? infoQuer(m) : listeQuer(m);
  return body + (m.msg ? `<div class="toast" style="bottom:60px">${esc(m.msg)}</div>` : '');
}

const AUSWAHL = ['AUS', 'WARTET_AUF_LÜFTUNG', 'AUFHEIZEN Feucht', 'AUFHEIZEN Heiß', 'BETRIEBSBEREIT Feucht', 'BETRIEBSBEREIT Heiß', 'LÜFTEN_NACHHEIZEN', 'Störung (Bus weg)',
  'Programm wählen', 'Feucht: Wert wählen', 'Wert ändern: Temperatur', 'Frei starten', 'System', 'Info'];
const karten = AUSWAHL.map((n) => `<figure><figcaption>${esc(n)}</figcaption><div class="s q">${renderQuer(SCENARIOS[n])}</div></figure>`).join('\n');
const kopf = html.split('<div id="app"')[0];
const out = kopf.replace('</style>', CSS + '</style>') + `<div class="raster">\n${karten}\n</div></body></html>\n`;
writeFileSync(OUT, out);
console.log(`geschrieben: ${OUT} (${AUSWAHL.length} Szenarien)`);
