// Holt HTML und Skript der Sauna-Seite aus firmware/platform/esp32/webui_sauna.h (Raw-String R"HTML( ... )HTML"). Bricht bei Musterbruch ab.
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';

const HERE = dirname(fileURLToPath(import.meta.url));
const HEADER = resolve(HERE, '../../firmware/platform/esp32/webui_sauna.h');
const INSERT = ')HTML" TR_WEB_JS R"HTML(';

// Texte wie scripts/gen_lang.py: Englisch als Rückfall, darüber die gewählte Sprache (SAUNA_LANG, Standard de)
export function texts(lang = process.env.SAUNA_LANG || 'de') {
  const T = {};
  for (const code of ['en', lang])
    for (const line of readFileSync(resolve(HERE, `../../firmware/lang/${code}.txt`), 'utf8').split(/\r?\n/)) {
      const m = line.match(/^\s*([a-z][\w.]*)\s*=\s*(.*?)\s*$/);
      if (m) T[m[1]] = m[2];
    }
  return T;
}

export function extractSaunaHtml(path = HEADER) {
  const src = readFileSync(path, 'utf8');
  const start = 'R"HTML(', end = ')HTML"';
  const i = src.indexOf(start), j = src.lastIndexOf(end);
  if (i < 0 || j < i) throw new Error(`webui_sauna.h: Raw-String-Muster nicht gefunden (${path})`);
  const html = src.slice(i + start.length, j);
  if (!html.includes('id="app"') || !html.includes('function render(')) throw new Error('webui_sauna.h: sieht nicht wie die Sauna-Seite aus');
  if (!html.includes(INSERT)) throw new Error('webui_sauna.h: Einfügestelle für die Texte fehlt');
  return html.replace(INSERT, () => `const T=${JSON.stringify(texts())};`);
}
export function extractScript(html) {
  const a = html.indexOf('<script>'), b = html.lastIndexOf('</script>');
  if (a < 0 || b < a) throw new Error('kein <script> gefunden');
  return html.slice(a + 8, b);
}
