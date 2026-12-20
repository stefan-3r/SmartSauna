import { defineConfig } from '@playwright/test';

// Optional: Browser per PW_WS=ws://<host>:<port>/ (entfernter Playwright-Server)
// (Systembibliotheken fehlen), daher ohne PW_WS sofort abbrechen; lokal auf einem Rechner mit Browser: PW_LOCAL=1.
if (!process.env.PW_WS && !process.env.PW_LOCAL)
  throw new Error('PW_WS (ws://172.17.0.1:8932/) setzen, oder PW_LOCAL=1 mit lokal installiertem Chromium');

const connect = process.env.PW_WS ? { connectOptions: { wsEndpoint: process.env.PW_WS } } : {};

export default defineConfig({
  workers: 1,          // ESP32 und Bus-Empfang teilen sich die CPU
  retries: 0,
  reporter: 'list',
  use: { screenshot: 'only-on-failure', trace: 'off', video: 'off', ...connect },
  projects: [
    // Standard: Mock im Browser, braucht keine Freigabe und kein Netz.
    { name: 'mock', testMatch: /mock\.spec\.mjs/, use: { baseURL: 'http://esp.mock' } },
  ],
});
