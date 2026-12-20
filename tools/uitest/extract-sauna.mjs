// Holt HTML und Skript der Sauna-Seite aus firmware/platform/esp32/webui_sauna.h (Raw-String R"HTML( ... )HTML"). Bricht bei Musterbruch ab.
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';

const HEADER = resolve(dirname(fileURLToPath(import.meta.url)), '../../firmware/platform/esp32/webui_sauna.h');

export function extractSaunaHtml(path = HEADER) {
  const src = readFileSync(path, 'utf8');
  const start = 'R"HTML(', end = ')HTML"';
  const i = src.indexOf(start), j = src.lastIndexOf(end);
  if (i < 0 || j < i) throw new Error(`webui_sauna.h: Raw-String-Muster nicht gefunden (${path})`);
  const html = src.slice(i + start.length, j);
  if (!html.includes('id="app"') || !html.includes('function render(')) throw new Error('webui_sauna.h: sieht nicht wie die Sauna-Seite aus');
  return html;
}
export function extractScript(html) {
  const a = html.indexOf('<script>'), b = html.lastIndexOf('</script>');
  if (a < 0 || b < a) throw new Error('kein <script> gefunden');
  return html.slice(a + 8, b);
}
