import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile, mkdtemp, writeFile, rm} from 'node:fs/promises';
import {join, resolve} from 'node:path';
import {tmpdir} from 'node:os';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

const path = process.argv[2];
if (!path) throw new Error('Provide the compiled Ridgeline HTML path.');
const main = await readFile(path);
const fixture = await mkdtemp(join(tmpdir(), 'xty-browser-font-'));
await writeFile(join(fixture, 'font.xtyc'),
  '@font-face{font-family:Remote;src:url(https://font.example.test/probe.woff2)}.title{font-family:Remote,system-ui}');
const checkFont = await web(parse('@A.Cn{}Ys{"./font.xtyc"}Yo{"font","https://font.example.test"}El{"h1","title","Font sample"}'),
  {sourceDirectory:fixture});
const server = createServer(({url}, response) => {
  if (url === '/' || url === '/font') response.writeHead(200, {'Content-Type':'text/html; charset=utf-8'})
    .end(url === '/' ? main : checkFont);
  else response.writeHead(204).end();
}).listen(0, '127.0.0.1');
await once(server, 'listening');
const address = 'http://127.0.0.1:' + server.address().port;
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER, args:['--no-proxy-server']});
const captures = process.env.XNY_SCREENSHOTS;
const failures = [];
try {
  const page = await browser.newPage({viewport:{width:1440,height:900}});
  page.on('pageerror', failure => failures.push(failure.message));
  page.on('console', message => { if (message.type() === 'error') failures.push(message.text()); });
  await page.goto(address);
  const marker = page.getByRole('button', {name:'Move Rim relay', exact:true});
  await marker.waitFor();
  await page.evaluate(() => document.fonts.ready);
  await page.waitForFunction(() => document.querySelector('canvas').width > 400);
  if (captures) await page.screenshot({path:resolve(captures,'Ridgeline-desktop.png'),animations:'disabled'});

  await page.getByRole('button', {name:'Light mode', exact:true}).click();
  assert.equal(await page.locator('html').getAttribute('data-tone'), 'light');
  await page.getByRole('button', {name:'Dark mode', exact:true}).click();
  await page.getByRole('button', {name:'Hide terrain', exact:true}).click();
  assert.equal(await page.locator('.map').getAttribute('data-layer'), 'plain');
  await page.getByRole('button', {name:'Show terrain', exact:true}).click();

  const filter = page.getByRole('searchbox', {name:'Find stations'});
  const region = page.getByRole('region', {name:'Survey stations'});
  await filter.fill('River');
  assert.equal(await region.getByRole('button').count(), 1);
  await filter.clear();
  await marker.focus();
  await page.keyboard.press('ArrowRight');
  assert.equal(await marker.evaluate(node => node.style.getPropertyValue('--left')), '40%');
  const box = await marker.boundingBox();
  await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await page.mouse.down();
  await page.mouse.move(box.x + 64, box.y + 55, {steps: 8});
  await page.mouse.up();
  const moved = await marker.evaluate(node => node.style.getPropertyValue('--left'));
  assert(parseFloat(moved) > 40);
  await page.reload();
  await marker.waitFor();
  assert.equal(await marker.evaluate(node => node.style.getPropertyValue('--left')), moved);
  await page.getByRole('button', {name:'Add station', exact:true}).click();
  await page.getByRole('button', {name:'Move Station 5', exact:true}).waitFor();
  await page.getByRole('button', {name:'Reset', exact:true}).click();
  assert.equal(await region.getByRole('button').count(), 4);
  const slider = page.getByRole('slider', {name:'Survey progress'});
  await slider.focus();
  await page.keyboard.press('End');
  assert.equal(await page.locator('.progress-label').textContent(), '100%');
  for (const width of [320,390,760,761,1024,1440]) {
    await page.setViewportSize({width,height:900});
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'Viewport width ' + width);
  }

  const mobile = await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2});
  mobile.on('pageerror', failure => failures.push(failure.message));
  await mobile.goto(address);
  await mobile.getByRole('button', {name:'Move Rim relay', exact:true}).waitFor();
  await mobile.evaluate(() => document.fonts.ready);
  if (captures) await mobile.screenshot({path:resolve(captures,'Ridgeline-mobile.png'),animations:'disabled'});
  await mobile.getByRole('button', {name:'Light mode', exact:true}).tap();
  assert.equal(await mobile.locator('html').getAttribute('data-tone'), 'light');

  let hits = 0;
  const font = await readFile(new URL('../assets/fonts/estedad/latin.woff2', import.meta.url));
  await page.route('https://font.example.test/probe.woff2', async route => {
    hits++;
    await route.fulfill({contentType:'font/woff2', headers:{'Access-Control-Allow-Origin':'*'}, body:font});
  });
  await page.goto(address + '/font');
  await page.getByRole('heading', {name:'Font sample'}).waitFor();
  assert(await page.evaluate(async () => (await document.fonts.load('16px Remote'))[0]?.status === 'loaded'));
  assert.equal(hits, 1);
  assert.deepEqual(failures, []);
  console.log('Ridgeline browser passed CSS, module startup, drag, keyboard, filters, theme, persistence, mobile and authorized online-font loading.');
} finally {
  await browser.close();
  server.close();
  await rm(fixture,{recursive:true,force:true});
}
