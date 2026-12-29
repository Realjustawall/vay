import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const target = process.argv[2];
if (!target) throw new Error('Provide the compiled Beacon HTML path.');
const bytes = await readFile(target);
const server = createServer(({url}, response) => {
  if (url === '/') response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(bytes);
  else response.writeHead(204).end();
}).listen(0,'127.0.0.1');
await once(server,'listening');
const address = 'http://127.0.0.1:' + server.address().port;
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER, args:['--no-proxy-server']});
const errors = [];
const captures = process.env.XNY_SCREENSHOTS;
try {
  const page = await browser.newPage({viewport:{width:1440,height:900}});
  page.on('pageerror', failure => errors.push(failure.message));
  page.on('console', message => {if (message.type() === 'error') errors.push(message.text());});
  await page.goto(address);
  await page.getByRole('heading',{name:'Telemetry console',exact:true}).waitFor();
  await page.evaluate(() => document.fonts.ready);
  await page.waitForFunction(() => document.querySelector('canvas')?.dataset.point === '20');
  assert.equal(await page.locator('.xty-instance').count(),6);
  assert.equal(await page.locator('[id$="--value"]').count(),6);
  assert.notEqual(await page.locator('#thermal--value').textContent(),await page.locator('#altitude--value').textContent());
  if (captures) await page.screenshot({path:resolve(captures,'Beacon-desktop.png'),animations:'disabled'});

  await page.getByRole('button',{name:'Thermal',exact:true}).click();
  await page.getByRole('region',{name:/Thermal at 00:20/}).waitFor();
  const slider = page.getByRole('slider',{name:'Playback seconds',exact:true});
  await slider.focus();
  await page.keyboard.press('End');
  await page.waitForFunction(() => document.querySelector('.clock').textContent === '02:00');
  const finalAltitude = await page.locator('#altitude--value').textContent();
  await page.getByRole('button',{name:'Start stream',exact:true}).click();
  await page.waitForFunction(() => {
    const value = Number(document.querySelector('canvas').dataset.point);
    return value > 1 && value < 120;
  });
  assert.notEqual(await page.locator('#altitude--value').textContent(),finalAltitude);
  await page.getByRole('button',{name:'Pause stream',exact:true}).click();
  const paused = await page.locator('.clock').textContent();
  await page.waitForTimeout(300);
  assert.equal(await page.locator('.clock').textContent(),paused);

  const mobile = await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2});
  mobile.on('pageerror', failure => errors.push(failure.message));
  await mobile.goto(address);
  await mobile.getByRole('heading',{name:'Telemetry console',exact:true}).waitFor();
  await mobile.evaluate(() => document.fonts.ready);
  await mobile.waitForFunction(() => document.querySelector('canvas')?.dataset.point === '20');
  if (captures) await mobile.screenshot({path:resolve(captures,'Beacon-mobile.png'),animations:'disabled'});
  for (const width of [320,390,640,641,900,1440]) {
    await page.setViewportSize({width,height:900});
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),'viewport '+width);
  }
  assert.deepEqual(errors,[]);
  console.log('Beacon passed repeated component layout, reactive updates, chart controls, pause and responsive widths.');
} finally {
  await browser.close();
  server.close();
}
