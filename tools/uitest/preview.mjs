// Erzeugt docs/UI/web-vorschau.html: alle Beispiel-Szenarien der Sauna-Seite statisch vorgerendert (ohne JavaScript, läuft in jedem Betrachter).
// Lauf: node tools/uitest/preview.mjs   (öffnet nichts, schreibt nur die Datei)
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';
import { extractSaunaHtml, extractScript } from './extract-sauna.mjs';
import { SCENARIOS } from './sauna-models.mjs';

const OUT = resolve(dirname(fileURLToPath(import.meta.url)), '../../docs/UI/web-vorschau.html');
const html = extractSaunaHtml();
const { render } = new Function(`${extractScript(html)}\nreturn {render};`)();
const kopf = html.split('<div id="app"')[0];   // Stile, Symbole und <body>
const esc = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;');
const karten = Object.entries(SCENARIOS).map(([name, m]) =>
  `<figure><figcaption>${esc(name)}</figcaption><div class="s">${render(m)}</div></figure>`).join('\n');
const out = kopf.replace('</style>', 'body{display:block;padding:16px}.raster{display:flex;flex-wrap:wrap;gap:20px;justify-content:center}' +
  'figure{margin:0}figcaption{font:600 13px sans-serif;margin:0 0 4px;max-width:320px}.s{pointer-events:none}</style>') +
  `<div class="raster">\n${karten}\n</div></body></html>\n`;
writeFileSync(OUT, out);
console.log(`geschrieben: ${OUT} (${out.length} Zeichen, ${Object.keys(SCENARIOS).length} Szenarien)`);
