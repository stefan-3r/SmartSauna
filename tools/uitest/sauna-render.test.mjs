// Render-Test der Sauna-Seite ohne Browser: render(model) ist eine reine Funktion. Lauf: node --test sauna-render.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { extractSaunaHtml, extractScript } from './extract-sauna.mjs';
import { SCENARIOS, BASE } from './sauna-models.mjs';

const html = extractSaunaHtml();
const script = extractScript(html);
const { render, foot } = new Function(`${script}\nreturn {render, foot};`)();   // ohne document: nur die Funktionen, kein DOM-Code

const count = (s, re) => (s.match(re) || []).length;
const balanced = (s, tag) => count(s, new RegExp(`<${tag}[\\s>]`, 'g')) === count(s, new RegExp(`</${tag}>`, 'g'));

test('Skript ist gültiges JavaScript', () => { assert.doesNotThrow(() => new Function(script)); });

test('alle Szenarien rendern, Tags ausgeglichen', () => {
  for (const [name, m] of Object.entries(SCENARIOS)) {
    const h = render(m);
    assert.ok(h.length > 100, name);
    for (const t of ['div', 'button', 'span', 'svg']) assert.ok(balanced(h, t), `${name}: <${t}> nicht ausgeglichen`);
    assert.ok(!/undefined|NaN|\[object/.test(h), `${name}: undefined/NaN im Ergebnis`);
  }
});

test('Symbole sind definiert', () => {
  const ids = new Set([...html.matchAll(/<symbol id="([^"]+)"/g)].map((x) => x[1]));
  for (const [name, m] of Object.entries(SCENARIOS))
    for (const u of render(m).matchAll(/href="#([^"]+)"/g)) assert.ok(ids.has(u[1]), `${name}: Symbol #${u[1]} fehlt`);
});

test('AUS: zwei Starttasten, Zahnrad, Feucht gesperrt bei Wasser leer', () => {
  const h = render(SCENARIOS['AUS']);
  assert.match(h, /data-k="heiss"/); assert.match(h, /data-k="feucht"/); assert.match(h, /data-k="gear"/);
  assert.ok(!/class="btn grow dis"/.test(h));
  const w = render(SCENARIOS['Wasser leer + Meldung']);
  assert.match(w, /btn grow dis" data-k="feucht"/); assert.match(w, /Wasser leer/); assert.match(w, /class="toast">Verdampfer nachfüllen/);
});

test('AUS: Starttasten zeigen die Programmwerte, bei Wasser leer statt der Feuchtewerte "Wasser leer"', () => {
  const h = render(SCENARIOS['AUS']);
  assert.match(h, /Heiß<span class="lbl"[^>]*>90 °C · 3:00 h</); assert.match(h, /Feucht<span class="lbl"[^>]*>55 °C · 75 % · 3:00 h</);
  const w = render(SCENARIOS['Wasser leer + Meldung']);
  assert.match(w, /Feucht<span class="lbl"[^>]*>Wasser leer</); assert.ok(!/55 °C · 75 %/.test(w));
});

test('Listen: scrollbarer Container, ab 6 Zeilen kompakt (System)', () => {
  const sys = render(SCENARIOS['System']);
  assert.match(sys, /<div class="lst kompakt">/); assert.equal(count(sys, /data-k="item"/g), 9);   // 7 Zeilen + Kindersicherung + Neustart-Taster
  assert.match(render(SCENARIOS['Programm wählen']), /<div class="lst">/);   // 3 Zeilen: normale Höhe
  assert.match(html, /\.lst\{[^}]*overflow-y:auto/);                          // wirklich scrollbar
  assert.match(html, /\.lst\.kompakt \.zeile\{min-height:46px/);
  for (const n of ['System', 'Programm wählen', 'Frei starten']) assert.ok(balanced(render(SCENARIOS[n]), 'div'), n);
});

test('WARTET: Hinweis, Restzeit in Minuten, Lüften und Überspringen', () => {
  const h = render(SCENARIOS['WARTET_AUF_LÜFTUNG']);
  assert.match(h, /Sauna ungelüftet/); assert.match(h, /Lüften startet in 38 min/); assert.match(h, /data-k="lueften"/); assert.match(h, /data-k="skip"/);
});

test('Betrieb: Karten mit Ist- und Zielwerten, Restzeit, Aus ohne Bestätigung', () => {
  const f = render(SCENARIOS['AUFHEIZEN Feucht']);
  assert.match(f, />48<\/span>/); assert.match(f, /Ziel 55 °C/); assert.match(f, /Ziel 75 %/); assert.match(f, />2:41</); assert.match(f, /von 3:00 h/); assert.match(f, /data-k="aus"/);
  assert.match(f, /width:80%;background:var\(--orange\)/); assert.match(f, /width:42%;background:var\(--blau\)/);
  for (const n of [0, 1, 2]) assert.match(f, new RegExp('class="karte on[^"]*" data-k="soll" data-n="' + n + '"'));   // Tipp auf Temperatur, Feuchte, Restzeit öffnet die Einstellung
  assert.ok(!/font-size:48px/.test(f));   // zweistellig: volle Größe
  const h = render(SCENARIOS['AUFHEIZEN Heiß']);   // Heiß: Feuchte inaktiv, grau, ohne Karte, Ziel und Tipp
  assert.match(h, /class="karte off"/); assert.ok(!/data-n="1"/.test(h)); assert.ok(!/Ziel \d+ %/.test(h));
  const b = render(SCENARIOS['BETRIEBSBEREIT Feucht']);
  assert.match(b, /Bereit/); assert.match(b, />2:12</); assert.match(b, /Ziel 55 °C/);
  const d = render({ ...SCENARIOS['BETRIEBSBEREIT Feucht'], istT: '105', sollT: '105' });   // dreistellige Temperatur: nur dort kleinere Schrift
  assert.match(d, /font-size:48px">105/); assert.match(d, /font-size:68px">2:12/);
});

test('Lüften: Countdown, Abbrechen statt Aus', () => {
  const h = render(SCENARIOS['LÜFTEN_NACHHEIZEN']);
  assert.match(h, /class="huge">0:38/); assert.match(h, /data-k="abbrechen"/); assert.ok(!/data-k="aus"/.test(h)); assert.match(h, />Abbrechen</);
});

test('Störung: rote Leiste nur mit Warndreieck, kein Text, Werte als veraltet', () => {
  const h = render(SCENARIOS['Störung (Bus weg)']);
  assert.match(h, /class="bar red"/); assert.match(h, /kz stale/);
  assert.ok(!/Keine Verbindung zur Leistungseinheit|Werte veraltet|>Störung</.test(h.replace(/aria-label="[^"]*"/g, '')));
  assert.match(h, /data-k="status" data-n="0"[^>]*><svg class="ico "><use href="#achtung"/);
});

test('Leiste: jedes Symbol auf der Startseite führt mit Zeilenindex zur Info', () => {
  const h = render(SCENARIOS['Wasser leer + Tür offen + WLAN getrennt']);
  assert.match(h, /data-k="status" data-n="1"[^>]*><svg class="ico "><use href="#wasser-leer"/);
  assert.match(h, /data-k="status" data-n="2"[^>]*><svg class="ico "><use href="#tuer-offen"/);
  assert.match(h, /class="ib nok" data-k="status" data-n="3"[^>]*><svg class="ico "><use href="#wlan-x"/);
  assert.ok(!/href="#mqtt"/.test(h));                                                        // mit Warnsymbolen weicht "MQTT ok" der Lampe
  assert.match(render({ ...SCENARIOS['AUS'], lampe: false, wasser: true }), /data-k="status" data-n="5"[^>]*><svg class="ico "><use href="#mqtt"/);
  const ok = render(SCENARIOS['AUS']);                                                       // auch bei ok antippbar
  assert.match(ok, /data-n="3"[^>]*><svg class="ico "><use href="#wlan"/); assert.ok(!/wasser-leer|tuer-offen/.test(ok));
});

test('Leiste: Lampe nur auf der Startseite und nur mit Licht', () => {
  assert.match(render(SCENARIOS['AUS']), /data-k="licht" aria-pressed="false"[^>]*><svg class="ico "><use href="#lampe"/);
  assert.match(render(SCENARIOS['AUS mit Licht an']), /aria-pressed="true"[^>]*><svg class="ico "><use href="#lampe-an"/);
  assert.ok(!/data-k="licht"/.test(render(SCENARIOS['System'])));
  assert.ok(!/data-k="licht"/.test(render({ ...SCENARIOS['AUS'], lampe: false })));
});

test('Leiste: WLAN und MQTT getrennt grau und durchgestrichen, MQTT nur wenn aktiv', () => {
  const h = render(SCENARIOS['WLAN und MQTT getrennt']);
  assert.match(h, /class="ib nok"[^>]*><svg class="ico "><use href="#wlan-x"/); assert.match(h, /class="ib nok"[^>]*><svg class="ico "><use href="#mqtt-x"/);
  assert.ok(!/mqtt/.test(render(SCENARIOS['MQTT nicht aktiv'])));
});

test('Leiste: Tür-Symbol nur wenn offen', () => {
  assert.match(render(SCENARIOS['Tür offen (Symbol)']), /#tuer-offen/);
  assert.ok(!/tuer-offen/.test(render(SCENARIOS['AUS'])));
});

test('Unterseiten: Leistensymbole ohne Tipp-Funktion', () => {
  assert.ok(!/data-k="status"/.test(render({ ...SCENARIOS['Info mit Fokus WLAN'], screen: 'SYSTEM_LISTE', items: [] })));
});

test('Zahnrad: Startseite und Unterseiten ja, Menü und Wert-Dialog nein', () => {   //
  const gear = (n) => /data-k="gear"/.test(render(SCENARIOS[n]));
  for (const n of ['AUS', 'AUFHEIZEN Feucht', 'LÜFTEN_NACHHEIZEN', 'Programm wählen', 'Heiß: Wert wählen', 'Im Betrieb (Zahnrad)', 'System', 'Info']) assert.ok(gear(n), n);
  for (const n of ['Menü (Aus)', 'Menü (Betrieb)', 'Wert ändern: Temperatur', 'Wert ändern: Laufzeit']) assert.ok(!gear(n), n);
  assert.ok(gear('System mit Störung (Zurück erreichbar)'));   // auch in der roten Leiste
});

test('Menü: Zeilen, gesperrtes Lüften, gelbe Wasserzeile oben', () => {
  const h = render(SCENARIOS['Menü (Betrieb)']);
  assert.match(h, /Programm[\s\S]*Jetzt lüften[\s\S]*System[\s\S]*Info/);
  assert.match(h, /zeile dis"[^>]*data-k="item" data-n="1"/);
  assert.match(render(SCENARIOS['Menü (Lüften)']), /Lüften abbrechen/);
  assert.match(render(SCENARIOS['Menü mit Wasserwarnung']), /data-n="0"[^>]*>[\s\S]{0,200}Wasser aufgefüllt/);
});

test('Info: angetippte Zeile ist hervorgehoben', () => {
  const h = render(SCENARIOS['Info mit Fokus WLAN']);
  assert.equal(count(h, /class="zeile fokus"/g), 1); assert.match(h, /fokus" style="cursor:default">WLAN/);
});

test('Störung auf Unterseiten: Zurück bleibt in der roten Leiste erreichbar', () => {
  for (const n of ['System mit Störung (Zurück erreichbar)', 'Info mit Störung und Wasser leer']) {
    const h = render(SCENARIOS[n]);
    assert.match(h, /class="bar red"/, n); assert.match(h, /data-k="back"/, n); assert.match(h, /#achtung/, n);
    assert.ok(!/data-k="status"/.test(h), n);   // auf Unterseiten kein zweiter Weg zur Info
  }
  const d = render({ ...SCENARIOS['Wert ändern: Temperatur'], bus: true });
  assert.match(d, /class="bar red"/); assert.match(d, /data-k="back"/);
});

test('Info: Zeilen ohne Bedienung, Stufen farbig, kein Pfeil', () => {
  const h = render(SCENARIOS['Info mit Störung und Wasser leer']);
  assert.equal(count(h, /class="zeile"/g), 7); assert.ok(!/data-k="item"/.test(h));
  assert.match(h, /192\.0\.2\.57/); assert.match(h, /keine Antwort/); assert.match(h, /color:var\(--rot\)/); assert.match(h, /color:#7a5c00/);
  assert.match(h, /class="lst kompakt"/);   // 7 Zeilen: gestaucht und scrollbar
});

test('Listen: Einträge klickbar mit Index, Starten nur bei Frei', () => {
  const p = render(SCENARIOS['Programm wählen']);
  assert.equal(count(p, /data-k="item"/g), 3); assert.match(p, /data-n="2"/); assert.match(p, /Frei starten/);
  assert.ok(!/data-k="start"/.test(p));
  const f = render(SCENARIOS['Frei starten']);
  assert.match(f, /data-k="start"/); assert.match(f, /aus<\/span>/);
});

test('Wert-Dialog: Ring, Plus/Minus mit Halten, Fertig, Zurück', () => {
  const h = render(SCENARIOS['Wert ändern: Temperatur']);
  assert.match(h, />60<span class="unit"> °C<\/span>/); assert.match(h, /var\(--orange\)/); assert.match(h, /data-k="minus" data-hold="1"/); assert.match(h, /data-k="plus" data-hold="1"/);
  assert.match(h, /data-k="fertig"/); assert.match(h, /data-k="back"/);
  assert.match(h, /stroke-dasharray="303\.9 653\.5"/);   // 62 % von 490,1 (4,901 je Prozent)
  assert.match(render(SCENARIOS['Wert ändern: Feuchte']), /var\(--blau\)/);
});

test('Texte vom Gerät werden maskiert (kein HTML-Einschleusen)', () => {
  const h = render({ ...BASE, msg: '<img src=x onerror=alert(1)>', istT: '"><b>' });
  assert.ok(!h.includes('<img') && !h.includes('<b>'));
  assert.match(h, /&lt;img/);
});

test('Fußzeile: Beobachtung, Nur lesen, Analyse-Link nur im DevMode', () => {
  assert.match(foot(BASE), /Beobachtung/); assert.match(foot(BASE), /href="\/analyse"/);
  assert.match(foot({ ...BASE, rw: false }), /Nur lesen/); assert.ok(!/analyse/.test(foot({ ...BASE, dev: false })));
  assert.match(foot({ ...BASE, plant: 'SIM' }), /Simulation/);
});

test('Info: nur die Zeile "Wasser leer" ist antippbar (Wasser aufgefüllt bestätigen)', () => {
  const items = [{ l: 'Bus', v: 'ok', e: false, k: 0 }, { l: 'Wasser leer', v: 'aufgefüllt?', e: true, k: 1 }, { l: 'Tür', v: 'zu', e: false, k: 0 }];
  const h = render({ ...BASE, screen: 'INFO', title: 'Info', items, focus: 1 });
  assert.equal(count(h, /data-k="item"/g), 1);
  assert.match(h, /data-k="item" data-n="1"/);
  for (const t of ['div', 'button', 'span']) assert.ok(balanced(h, t), `<${t}> nicht ausgeglichen`);
  const ohne = render({ ...BASE, screen: 'INFO', title: 'Info', items: items.map((i) => ({ ...i, e: false })) });
  assert.equal(count(ohne, /data-k="item"/g), 0);
});

test('Restzeitkarte beim Aufheizen: Prognose, bereit ca. hh:mm Uhr, Balken von rechts', () => {
  const ohne = render(SCENARIOS['AUFHEIZEN Feucht']);
  assert.match(ohne, /von 3:00 h/); assert.ok(!/bereit ca\./.test(ohne) && !/right:0/.test(ohne));   // ohne Modell: Restlaufzeit, Balken von links
  const mit = render(SCENARIOS['AUFHEIZEN Feucht mit Prognose']);
  assert.match(mit, /bereit ca\. \d\d:\d\d Uhr/); assert.match(mit, />0:23</); assert.ok(!/von 3:00 h/.test(mit));
  assert.match(mit, /left:auto;right:0;background/);
  assert.match(render({ ...SCENARIOS['AUFHEIZEN Feucht mit Prognose'], bereitUm: '18:13' }), /bereit ca\. 18:13 Uhr/);   // Uhrzeit der Steuerung vor der Browseruhr
  assert.ok(!/undefined|NaN/.test(mit));
});

test('Zeitstart: Uhrzeit-Dialog mit Pfeilen für Stunde und Minute, ohne Zahnrad', () => {
  const h = render(SCENARIOS['Zeitstart: Uhrzeit']);
  for (const n of [0, 1, 2, 3]) assert.match(h, new RegExp('data-k="zeit" data-n="' + n + '" data-hold'));
  assert.match(h, />06</); assert.match(h, />30</); assert.match(h, /data-k="fertig"/);
  assert.ok(!/data-k="gear"/.test(h));
  assert.match(render(SCENARIOS['Zeitstart']), /Fertig um/);
});

test('Zeitstart: Schalter ohne Pfeil, Programm als Kacheln, Info-Zeilen ohne Pfeil und ohne Klick', () => {
  const h = render(SCENARIOS['Zeitstart']);
  assert.match(h, /role="switch" aria-checked="true"/); assert.match(h, /class="sw on"/);
  assert.match(h, /class="kachel on f" data-k="item" data-n="11"/); assert.match(h, /class="kachel" data-k="item" data-n="10"/);
  assert.equal(count(h, /data-k="item"/g), 4);   // Schalter, zwei Kacheln, Fertig um; die Info-Zeilen nicht
  assert.equal(count(h, /class="ico pf"/g), 1);   // Pfeil nur bei "Fertig um"
});

test('System: Neustart als Taster, scharf gelb mit Rückfrage', () => {
  const n = render(SCENARIOS['System']);
  assert.match(n, /class="btn"[^>]*>.*Neustart/); assert.match(n, /Zweimal tippen/);
  const s = render(SCENARIOS['System: Neustart scharf']);
  assert.match(s, /Wirklich neu starten\? Nochmal tippen/); assert.match(s, /background:var\(--gelb\)/);
});

test('Startseite: Zeitstart-Chip mit Wecker, Zielzeit und Programmsymbol statt "Aus"; ohne Zeitstart unverändert', () => {
  const f = render(SCENARIOS['AUS mit Zeitstart']);
  assert.match(f, /class="mode zs"/); assert.match(f, /#wecker/); assert.match(f, />18:00</); assert.match(f, /<span>18:00<\/span><svg class=\"ico \" style=\"color:var\(--blau\)\"><use href=\"#tropfen\"/);
  assert.ok(!/mode muted">Aus/.test(f));
  assert.match(render(SCENARIOS['AUS mit Zeitstart Heiß']), /#flamme/);
  assert.match(render(SCENARIOS['AUS']), /mode muted">Aus/);
  assert.ok(!/class="mode zs"/.test(render(SCENARIOS['Zeitstart'])));   // nur auf der Startseite
});

test('Abgleichslicht: blinkt bei sync 1, Dauerlicht bei sync 2, sonst nichts; links von den Symbolen, nur Anzeige', () => {
  const aus = render(BASE);
  assert.ok(!/class="sync/.test(aus));
  const h1 = render({ ...BASE, sync: 1 });
  assert.match(h1, /<span class="right"><span class="sync s1"[^>]*animation-delay:-\d+ms[^>]*><\/span><button/);   // vor den Symbolen, Blinkphase an der Uhr
  assert.ok(!/<button[^>]*class="[^"]*sync/.test(h1));   // kein Tipp-Ziel
  const h2 = render({ ...BASE, sync: 2 });
  assert.match(h2, /class="sync s2"/); assert.ok(!/animation-delay/.test(h2));
  assert.match(render({ ...BASE, sync: 1, bus: true }), /class="bar red">.*class="sync s1"/);   // auch in der roten Leiste
});

test('ohne Verdampfer (steam:false): eine Starttaste "Start", keine Feuchte in Start- und Betriebsansicht', () => {
  const aus = render({ ...BASE, steam: false, state: 'AUS', heissInfo: '90 °C · 3:00 h' });
  assert.equal(count(aus, /data-k="heiss"/g), 1);
  assert.ok(!/data-k="feucht"/.test(aus) && !/Feucht/.test(aus));
  assert.match(aus, /Start/);
  const heizt = render({ ...BASE, steam: false, state: 'AUFHEIZEN', modus: 'FLAMME', istT: '72', sollT: '90', ziele: true, rest: '2:41', gesamt: '3:00', zeigeH: false });
  assert.equal(count(heizt, /data-k="soll"/g), 2);   // Temperatur und Zeit, keine Feuchtekarte
  assert.ok(!/data-n="1"/.test(heizt) && !/ Heiß/.test(heizt));
  for (const t of ['div', 'button', 'span', 'svg']) assert.ok(balanced(heizt, t), `<${t}> nicht ausgeglichen`);
  const wartet = render({ ...BASE, steam: false, state: 'WARTET_AUF_LUEFTUNG', restSek: 600 });
  assert.equal(count(wartet, /data-k="heiss"/g), 1);
  assert.ok(!/data-k="feucht"/.test(wartet));
});

test('Kindersicherung: Ziffernfeld, Punkte, Sperre ohne Tasten, Schloss in der Leiste', () => {
  const h = render(SCENARIOS['Kindersicherung: Code eingeben']);
  assert.equal(count(h, /data-k="pin"/g), 11); assert.equal(count(h, /<i class="on">/g), 2); assert.match(h, /data-k="back"/); assert.match(h, /Kindersicherung/);
  assert.match(render(SCENARIOS['Kindersicherung: falscher Code']), /class="sub err">Falscher Code/);
  const z = render(SCENARIOS['Kindersicherung: gesperrt']);
  assert.ok(!/data-k="pin"/.test(z)); assert.match(z, /Gesperrt<b>4:37</);
  assert.match(render({ ...BASE, kisi: true }), /#schloss/); assert.ok(!/#schloss/.test(render(BASE)));
});

test('Meldungen: Farbe nach Art (Info, Warnung, Störung)', () => {
  const h = (msgArt) => render({ ...BASE, msg: 'x', msgArt });
  assert.match(h(0), /class="toast">x/); assert.match(h(1), /class="toast warn">x/); assert.match(h(2), /class="toast err">x/);
});
