// Holt das HTML der ESP32-Web-UI aus firmware/devtools/webui.h (Raw-String R"HTML( ... )HTML").
// Bricht laut ab, wenn das Muster nicht passt, damit der Test nie gegen eine veraltete oder leere Seite läuft.
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';

const HEADER = resolve(dirname(fileURLToPath(import.meta.url)), '../../firmware/devtools/webui.h');

export function extractWebuiHtml(path = HEADER) {
  const src = readFileSync(path, 'utf8');
  const start = 'R"HTML(', end = ')HTML"';
  const i = src.indexOf(start), j = src.lastIndexOf(end);
  if (i < 0 || j < i) throw new Error(`webui.h: Raw-String-Muster ${start}...${end} nicht gefunden (${path})`);
  const html = src.slice(i + start.length, j);
  if (!html.includes('<title>Sauna-Steuerung</title>') || !html.includes('id="btns"'))
    throw new Error('webui.h: extrahiertes HTML sieht nicht wie die Sauna-UI aus');
  return html;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const h = extractWebuiHtml(process.argv[2]);
  console.log(`ok: ${h.length} Zeichen`);
}
