// Mock des ESP32-Webservers im Browser (page.route), kein Netzwerk. Wire-Format wie net.cpp:
// GET / -> HTML, GET /log?since=N -> Text + Header X-Next, POST /cmd (Body = Befehlszeile) -> "ok".
// Der Mock kennt nur mark/note/status/help, alles andere -> 403 (nie Sende-/Konfigurationsbefehle).
import { extractWebuiHtml } from './extract-webui.mjs';

const ALLOWED = ['mark', 'note', 'status', 'help'];   // nur harmlose Befehle
export const BASE = 'http://esp.mock';

export const SAMPLE_LOG = [
  '# Build: Test | 2026-11-17 12:00',
  '{"id":1,"t_us":1000000,"label":"","kennung":"7B","crc_a":1,"crc_b":1,"A":"ED F1 5D 7B","B":"00 11"}',
  '{"id":2,"t_us":1500000,"label":"","kennung":"77","crc_a":0,"crc_b":0,"A":"AF 77 FB","B":"00"}',
  '{"mark":"ofenein","t_us":2000000}',
];

export async function installMock(page, { log = SAMPLE_LOG } = {}) {
  const html = extractWebuiHtml();
  const cmds = [];
  let delivered = false;
  await page.route('**/*', (route) => route.abort());   // alles außerhalb des Mocks ins Leere (kein Netz, auch nicht mit Freigabe)
  await page.route(`${BASE}/**`, async (route) => {
    const req = route.request();
    const url = new URL(req.url());
    if (url.pathname === '/') return route.fulfill({ status: 200, contentType: 'text/html; charset=utf-8', body: html });
    if (url.pathname === '/log') {
      const body = delivered ? '' : log.join('\n') + '\n';
      delivered = true;
      return route.fulfill({ status: 200, contentType: 'text/plain; charset=utf-8', headers: { 'X-Next': String(log.length) }, body });
    }
    if (url.pathname === '/cmd' && req.method() === 'POST') {
      const line = (req.postData() || '').trim();
      cmds.push(line);
      if (!ALLOWED.includes(line.split(' ')[0])) return route.fulfill({ status: 403, body: 'forbidden\n' });
      return route.fulfill({ status: 200, body: 'ok\n' });
    }
    return route.fulfill({ status: 404, body: 'not found\n' });
  });
  return { cmds };
}
