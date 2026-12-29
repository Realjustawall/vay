import assert from 'node:assert/strict';
import {once} from 'node:events';
import {readFile} from 'node:fs/promises';
import {createServer} from 'node:http';
import test from 'node:test';
import {fileURLToPath} from 'node:url';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

const examples = new URL('../examples/', import.meta.url);

async function fixture(t, remoteFont = false) {
  const source = await readFile(new URL('watchtower.vay', examples), 'utf8');
  const fontUrl = 'https://fonts.example.test/test.woff2';
  const program = remoteFont ? source.replace('Tf{"assets/watchtower/estedad-arabic.woff2"', 'Tf{"' + fontUrl + '"') : source;
  const html = await web(parse(program), {sourceDirectory: fileURLToPath(examples)});
  const server = createServer(({url}, response) => {
    if (url === '/') response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(html);
    else response.writeHead(204).end();
  });
  const ready = once(server, 'listening');
  server.listen(0, '127.0.0.1');
  await ready;
  t.after(() => new Promise(resolve => server.close(resolve)));
  const browser = await chromium.launch({executablePath: process.env.XNY_BROWSER, headless: true});
  t.after(() => browser.close());
  const page = await browser.newPage({viewport: {width: 1330, height: 900}});
  page.setDefaultTimeout(10_000);
  const failures = [];
  page.on('pageerror', error => failures.push(error.message));
  page.on('console', message => { if (message.type() === 'error') failures.push(message.text()); });
  const remoteRequests = [];
  if (remoteFont) {
    await page.route(fontUrl, async route => {
      remoteRequests.push(route.request().url());
      await route.fulfill({contentType: 'font/woff2', headers: {'Access-Control-Allow-Origin': '*'},
        body: await readFile(new URL('assets/watchtower/estedad-arabic.woff2', examples))});
    });
  }
  await page.goto('http://127.0.0.1:' + server.address().port);
  await page.getByRole('heading', {name: 'بازبینی حسگر', exact: true}).waitFor();
  return {page, failures, remoteRequests};
}

test('RTL navigation changes physical edge, minimizes, opens fullscreen and adapts on mobile',
  {timeout: 45_000}, async t => {
    const {page, failures} = await fixture(t);
    const bar = page.locator('.xny-nav-bar');
    const content = page.locator('.xny-nav-content');
    const boxes = async () => [await bar.boundingBox(), await content.boundingBox()];
    let [a, b] = await boxes();
    assert.ok(a.x > b.x);
    assert.equal(await bar.getAttribute('dir'), 'rtl');
    await bar.getByRole('img', {name: 'نشان دیدبان'}).waitFor();
    assert.ok(await bar.locator('img').evaluate(image => image.complete && image.naturalWidth > 0));
    await bar.getByRole('button', {name: 'تنظیم جای نوار'}).click();
    const placement = bar.getByLabel('جای نوار ناوبری', {exact: true});
    for (const [option, relation] of [
      ['left', (bar, content) => bar.x < content.x],
      ['top', (bar, content) => bar.y < content.y],
      ['bottom', (bar, content) => bar.y > content.y],
      ['right', (bar, content) => bar.x > content.x]
    ]) {
      await placement.selectOption(option);
      assert.ok(relation(...await boxes()), option);
    }
    await bar.getByRole('button', {name: 'جمع کردن نوار', exact: true}).click();
    assert.equal(await bar.getByRole('navigation', {name: 'صفحه‌ها'}).count(), 0);
    await bar.getByRole('button', {name: 'باز کردن نوار', exact: true}).click();
    const toggle = bar.getByRole('button', {name: 'ناوبری تمام‌صفحه', exact: true});
    await toggle.click();
    const overlay = page.getByRole('dialog', {name: 'ناوبری تمام‌صفحه'});
    assert.ok(await overlay.isVisible());
    const fullBox = await overlay.boundingBox();
    assert.ok(fullBox.width >= 1329 && fullBox.height >= 899);
    await overlay.getByRole('button', {name: 'تصاویر', exact: true}).click();
    await overlay.waitFor({state: 'hidden'});
    const poster = page.getByRole('img', {name: 'نمودار فشار حسگر و خط نشانهٔ زمان', exact: true});
    await poster.waitFor();
    assert.ok(await poster.evaluate(image => image.complete && image.naturalWidth === 960));
    await toggle.click();
    await page.keyboard.press('Escape');
    await overlay.waitFor({state: 'hidden'});
    assert.ok(await toggle.evaluate(node => node === document.activeElement));
    await page.setViewportSize({width: 390, height: 844});
    await page.reload();
    [a, b] = await boxes();
    assert.ok(a.y < b.y);
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true);
    assert.equal(await bar.getByRole('navigation', {name: 'صفحه‌ها'}).count(), 0);
    assert.deepEqual(failures, []);
  });

test('embedded font, video and audio work with transport controls and fullscreen fallback',
  {timeout: 50_000}, async t => {
    const {page, failures} = await fixture(t);
    assert.equal(await page.locator('main').getAttribute('data-xny-custom-font'), 'true');
    const fonts = await page.evaluate(async () =>
      (await document.fonts.load('600 18px "XNY Authored"', 'دیدبان')).map(font => font.status));
    assert.deepEqual(fonts, ['loaded']);
    assert.match(await page.locator('main').evaluate(el => getComputedStyle(el).fontFamily), /XNY Authored/);

    const player = page.getByRole('region', {name: 'بازپخش نمودار فشار', exact: true});
    const video = player.locator('video');
    await page.waitForFunction(() => document.querySelector('video')?.duration > 4);
    await player.getByRole('button', {name: 'پخش', exact: true}).click();
    await page.waitForFunction(() => {
      const current = document.querySelector('video');
      return !current.paused && current.currentTime > .05;
    });
    await player.getByRole('button', {name: 'قطع صدا', exact: true}).click();
    assert.equal(await video.evaluate(node => node.muted), true);
    await player.getByLabel('سرعت پخش', {exact: true}).selectOption('1.5');
    assert.equal(await video.evaluate(node => node.playbackRate), 1.5);
    await player.getByRole('button', {name: 'جمع کردن پلیر', exact: true}).click();
    assert.equal(await player.getAttribute('data-minimized'), 'true');
    assert.equal(await video.evaluate(node => node.paused), false);
    await player.getByRole('button', {name: 'باز کردن پلیر', exact: true}).click();
    const time = player.getByLabel('زمان پخش', {exact: true});
    await player.getByRole('button', {name: 'توقف موقت', exact: true}).click();
    await time.focus();
    await page.keyboard.press('End');
    await page.waitForFunction(() => document.querySelector('video')?.currentTime > 4);

    await player.evaluate(element => { element.requestFullscreen = () => Promise.reject(new Error('Unsupported')); });
    await player.getByRole('button', {name: 'پلیر تمام‌صفحه', exact: true}).click();
    const dialog = page.getByRole('dialog', {name: 'بازپخش نمودار فشار', exact: true});
    assert.equal(await dialog.getAttribute('data-overlay'), 'true');
    await page.keyboard.press('Escape');
    await dialog.waitFor({state: 'detached'});

    await page.getByRole('tab', {name: 'هشدار صوتی', exact: true}).click();
    const audio = page.getByRole('region', {name: 'صدای آزمایشی حسگر', exact: true});
    await page.waitForFunction(() => document.querySelector('audio')?.duration >= 5);
    await audio.getByRole('button', {name: 'پخش', exact: true}).click();
    await page.waitForFunction(() => document.querySelector('audio')?.currentTime > .06);
    await page.getByRole('tab', {name: 'ویدیوی ثبت', exact: true}).click();
    await page.waitForFunction(() => document.querySelector('audio')?.paused === true);
    assert.deepEqual(failures, []);
  });

test('a direct HTTPS font loads from an allowed origin when CORS permits it', {timeout: 30_000}, async t => {
  const {page, failures, remoteRequests} = await fixture(t, true);
  assert.deepEqual(await page.evaluate(async () =>
    (await document.fonts.load('600 18px "XNY Authored"', 'دیدبان')).map(font => font.status)), ['loaded']);
  assert.deepEqual(remoteRequests, ['https://fonts.example.test/test.woff2']);
  assert.deepEqual(failures, []);
});
