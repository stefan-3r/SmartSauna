import { test, expect } from '@playwright/test';
import { installMock, BASE } from '../mock.mjs';

let mock;
test.beforeEach(async ({ page }) => {
  mock = await installMock(page);
  await page.goto(`${BASE}/`);
});

test('Seite zeigt Log und Verbindungsstatus', async ({ page }) => {
  await expect(page.locator('#st')).toContainText('verbunden');
  await expect(page.locator('#log')).toContainText('# Build: Test');
  await expect(page.locator('#log')).toContainText('"mark":"ofenein"');
});

test('Schnellbuttons: Ofen und Verdampfer getrennt, kein einfaches ein/aus', async ({ page }) => {
  for (const n of ['ofenein', 'ofenaus', 'verdampferein', 'verdampferaus', 'fanon', 'fanoff'])
    await expect(page.getByRole('button', { name: n, exact: true })).toBeVisible();
  await expect(page.getByRole('button', { name: 'ein', exact: true })).toHaveCount(0);
  await expect(page.getByRole('button', { name: 'aus', exact: true })).toHaveCount(0);
});

for (const n of ['ofenein', 'ofenaus', 'verdampferein', 'verdampferaus', 'fanon', 'fanoff']) {
  test(`Button ${n} sendet mark ${n}`, async ({ page }) => {
    await page.getByRole('button', { name: n, exact: true }).click();
    await expect.poll(() => mock.cmds).toContain(`mark ${n}`);
  });
}

test('Werte-Button: Karte, Eingabe, note mit Versatz', async ({ page }) => {
  await page.getByRole('button', { name: 'settemp=', exact: true }).click();
  const card = page.locator('.card');
  await expect(card).toHaveCount(1);
  await card.locator('input.v').fill('58');
  await card.getByRole('button', { name: 'Senden' }).click();
  await expect.poll(() => mock.cmds.at(-1)).toMatch(/^note -\d+ settemp=58$/);
  await expect(card).toHaveCount(0);
});

test('Befehlszeile sendet Text', async ({ page }) => {
  await page.locator('#cmd').fill('status');
  await page.locator('#f button').click();
  await expect.poll(() => mock.cmds).toContain('status');
});

test('Filter "nur Marker/Infos" blendet Telegramme aus', async ({ page }) => {
  await expect(page.locator('#log')).toContainText('"kennung":"7B"');
  await page.locator('#onlyinfo').check();
  await expect(page.locator('#log')).not.toContainText('"kennung":"7B"');
  await expect(page.locator('#log')).toContainText('"mark":"ofenein"');
});

test('Pause schaltet Beschriftung um', async ({ page }) => {
  const b = page.locator('#pause');
  await b.click();
  await expect(b).toHaveText('Weiter');
  await b.click();
  await expect(b).toHaveText('Pause');
});
