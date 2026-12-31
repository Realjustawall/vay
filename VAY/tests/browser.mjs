import {examplesByTarget} from '../tools/example-targets.mjs';
import assert from 'node:assert/strict';
import {once} from 'node:events';
import {mkdtemp, rm} from 'node:fs/promises';
import {createServer} from 'node:http';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {loadProgram} from '../src/input.mjs';
import {fileURLToPath} from 'node:url';

const examples = new URL('../examples/', import.meta.url);

test('compiled applications render and preserve browser data across restarts', {timeout: 90_000}, async t => {
  const profile = await mkdtemp(join(tmpdir(), 'xny-browser-'));
  t.after(() => rm(profile, {recursive: true, force: true}));

  const pages = new Map();
  for (const name of (await examplesByTarget(examples)).web) {
    const ir = await loadProgram(fileURLToPath(new URL(name, examples)));
    pages.set('/' + name.replace(/\.vay$/, '.html'), await web(ir, {sourceDirectory: fileURLToPath(examples)}));
  }
  assert.ok(pages.size > 0, 'No example pages were compiled.');

  const server = createServer((request, response) => {
    const html = pages.get(request.url);
    if (!html) {
      response.writeHead(request.url === '/favicon.ico' ? 204 : 404).end();
      return;
    }
    response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(html);
  });
  const listening = once(server, 'listening');
  server.listen(0, '127.0.0.1');
  await listening;
  t.after(() => new Promise(resolve => server.close(resolve)));
  const base = 'http://127.0.0.1:' + server.address().port;

  const browserErrors = [];
  async function withBrowser(workflow) {
    const browser = await chromium.launchPersistentContext(profile, {
      executablePath: process.env.XNY_BROWSER,
      headless: true
    });
    try {
      const page = browser.pages()[0];
      page.setDefaultTimeout(5000);
      page.on('pageerror', error => browserErrors.push(page.url() + ' ' + error.message));
      page.on('console', message => {
        if (message.type() === 'error') browserErrors.push(page.url() + ' ' + message.text());
      });
      const open = async path => {
        const response = await page.goto(base + path);
        assert.equal(response.status(), 200);
        await page.locator('#root > main').waitFor({state: 'visible'});
      };
      await workflow(page, open);
    } finally {
      await browser.close();
    }
  }

  await withBrowser(async (page, open) => {
    for (const path of pages.keys()) await open(path);

    await open('/counter.html');
    const count = page.locator('output[aria-label="Count"]');
    assert.equal(await count.textContent(), '1');
    await page.getByRole('button', {name: '+2'}).click();
    assert.equal(await count.textContent(), '3');
    await page.getByRole('button', {name: '−2'}).click();
    assert.equal(await count.textContent(), '1');

    await open('/todo.html');
    await page.getByLabel('Task', {exact: true}).fill('Review release');
    await page.getByRole('button', {name: 'Add', exact: true}).click();
    await page.getByRole('checkbox', {name: 'Review release'}).check();

    await open('/stock-ledger.html');
    await page.getByRole('button', {name: 'Add record'}).click();
    const dialog = page.getByRole('dialog');
    await dialog.getByLabel('SKU').fill('XNY-001');
    await dialog.getByLabel('Item').fill('Sample stock');
    await dialog.getByLabel('On Hand').fill('4');
    await dialog.getByLabel('Unit Price').fill('12.50');
    await dialog.getByLabel('Active').selectOption('true');
    await dialog.getByRole('button', {name: 'Save record'}).click();
    await dialog.waitFor({state: 'hidden'});
    await page.getByRole('button', {name: 'Edit Sample stock'}).waitFor();
    await page.locator('output[aria-label="Items at or below 5 units"]').getByText('1', {exact: true}).waitFor();
  });

  await withBrowser(async (page, open) => {
    await open('/todo.html');
    const task = page.getByRole('checkbox', {name: 'Review release'});
    await task.waitFor();
    assert.equal(await task.isChecked(), true);

    await page.setViewportSize({width: 390, height: 844});
    await open('/stock-ledger.html');
    await page.getByRole('list', {name: 'Records', exact: true}).waitFor();
    assert.equal(await page.getByRole('region', {name: 'Records table'}).count(), 0);
    const edit = page.getByRole('button', {name: 'Edit Sample stock'});
    await edit.click();
    const dialog = page.getByRole('dialog');
    assert.equal(await dialog.getByLabel('Item').inputValue(), 'Sample stock');
    assert.equal(await dialog.getByLabel('On Hand').inputValue(), '4');
    await dialog.getByLabel('On Hand').fill('9');
    await dialog.getByRole('button', {name: 'Save record'}).click();
    await dialog.waitFor({state: 'hidden'});
    await page.reload();
    await page.locator('output[aria-label="Items at or below 5 units"]').getByText('0', {exact: true}).waitFor();
    await edit.click();
    assert.equal(await dialog.getByLabel('On Hand').inputValue(), '9');
    await dialog.getByRole('button', {name: 'Delete…'}).click();
    await dialog.getByRole('button', {name: 'Delete record'}).click();
    await edit.waitFor({state: 'hidden'});
    await page.reload();
    await page.getByText('Add a record to start this table.', {exact: true}).waitFor();
  });

  assert.deepEqual(browserErrors, []);
});
