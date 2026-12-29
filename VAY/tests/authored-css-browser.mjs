import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const target = process.argv[2];
if (!target) throw new Error('Provide the URL or compiled HTML path for Stratum.');
const remote = /^https?:/.test(target);
const html = remote ? null : await readFile(target);
const server = html && createServer(({url}, response) => {
  if (url === '/') response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(html);
  else response.writeHead(204).end();
}).listen(0, '127.0.0.1');
if (server) await once(server, 'listening');
const address = remote ? target : 'http://127.0.0.1:' + server.address().port;
const browser = await chromium.launch({executablePath: process.env.XNY_BROWSER, args: ['--no-proxy-server']});
const errors = [];
const captures = process.env.XNY_SCREENSHOTS;
try {
  const page = await browser.newPage({viewport: {width: 1440, height: 900}, reducedMotion: 'no-preference'});
  page.on('pageerror', failure => errors.push(failure.message));
  page.on('console', message => {
    if (message.type() === 'error' && !message.text().includes('404')) errors.push(message.text());
  });
  await page.goto(address);
  await page.getByRole('heading', {name:'A canyon in layers', exact:true}).waitFor();
  await page.evaluate(async () => {
    await document.fonts.ready;
    await Promise.all(document.getAnimations().map(animation => animation.finished));
  });
  assert.equal(await page.title(), 'A canyon in layers');
  assert.equal(await page.locator("main").evaluate(node => getComputedStyle(node).backgroundColor), "rgb(21, 19, 19)");
  assert.equal(await page.locator('#site').evaluate(node => getComputedStyle(node).borderRadius), '20px');
  assert(await page.locator('#site').evaluate(node => getComputedStyle(node).backgroundImage.includes('data:image/webp')));
  assert.equal(await page.locator('[data-xny-el="intro"]').evaluate(node => getComputedStyle(node).animationName), 'x-arrive');
  if (captures) await page.screenshot({path: resolve(captures, 'Stratum-desktop.png'), animations:'disabled'});
  const cta = page.getByRole('link', {name:'Open survey log', exact:true});
  await cta.hover();
  await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-xny-el="intro"] a')).backgroundColor === 'rgb(255, 224, 204)');
  await cta.focus();
  assert.equal(await cta.evaluate(node => getComputedStyle(node).outlineStyle), 'solid');
  await cta.click();
  assert.equal(new URL(page.url()).hash, '#survey');
  await page.getByRole('button', {name:'Play', exact:true}).click();
  await page.waitForFunction(() => document.querySelector('video').currentTime > .1);
  await page.getByRole('button', {name:'Pause', exact:true}).click();
  assert(await page.locator('video').evaluate(video => video.paused));

  const phone = await browser.newPage({viewport: {width:390,height:844}, hasTouch:true,
    isMobile:true, deviceScaleFactor:2, reducedMotion:'reduce'});
  phone.on('pageerror', failure => errors.push(failure.message));
  await phone.goto(address);
  await phone.getByRole('heading', {name:'A canyon in layers', exact:true}).waitFor();
  await phone.evaluate(() => document.fonts.ready);
  assert(await phone.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth));
  assert.equal(await phone.locator('#site').evaluate(node => getComputedStyle(node).borderRadius), '13px');
  assert.equal(await phone.locator('[data-xny-el="intro"]').evaluate(node => getComputedStyle(node).animationName), 'none');
  assert.equal(await phone.locator('[data-xny-el="brief"]').evaluate(node => getComputedStyle(node).paddingTop), '16px');
  if (captures) await phone.screenshot({path: resolve(captures, 'Stratum-mobile.png'), animations:'disabled'});
  for (const width of [320, 390, 540, 700, 701, 768, 1024, 1440, 1920]) {
    await page.setViewportSize({width, height: 900});
    const layout = await page.evaluate(() => {
      const hero = document.querySelector('#site').getBoundingClientRect();
      const survey = document.querySelector('#survey');
      return {margin: hero.left, heroWidth: hero.width, overflow: document.documentElement.scrollWidth > innerWidth,
        surveyColumns: getComputedStyle(survey).gridTemplateColumns.split(' ').length};
    });
    const heroWidth = Math.min(1280, width - (width <= 700 ? 32 : 88));
    assert(Math.abs(layout.heroWidth - heroWidth) < 0.1, 'Hero size at ' + width);
    assert(Math.abs(layout.margin - (width - heroWidth) / 2) < 0.1, 'Page gutters at ' + width);
    assert.equal(layout.surveyColumns, width <= 700 ? 1 : 2, 'Survey columns at ' + width);
    assert.equal(layout.overflow, false, 'Horizontal overflow at ' + width);
  }
  assert.deepEqual(errors, []);
  console.log('Stratum: embedded texture, pixel geometry at nine widths, container rules, hover and focus, reduced motion, link navigation and video playback passed.');
} finally {
  await browser.close();
  server?.close();
}
