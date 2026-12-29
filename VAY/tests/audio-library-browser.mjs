import {strict as assert} from 'node:assert';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {fileURLToPath} from 'node:url';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

const examples = fileURLToPath(new URL('../examples/', import.meta.url));
const fixture = process.argv[2] ? null : await web(parse(`
@A.
A{"tone-test"}
Th{27,1,1,2}
Ux{24,6,"assets/watchtower/sensor-poster.png",13}
Mu{"Tone Library","Calibration","Media fixture",""}
Px{"library","right"}
Px{"now-playing","left"}
Px{"player","top"}
Px{"search","end"}
Px{"controls","end"}
Px{"feature","after-tracks"}
Pc{"previous,play,next,shuffle,repeat"}
Tr{"assets/watchtower/sensor-alert.wav","Reference","Lab","Check",""}
`), {sourceDirectory: examples});
const server = fixture ? createServer(({url}, response) => {
  if (url === '/') response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(fixture);
  else response.writeHead(204).end();
}).listen(0, '127.0.0.1') : null;
if (server) await once(server, 'listening');
const address = process.argv[2] ?? ('http://127.0.0.1:' + server.address().port);
const title = server ? 'Calibration' : 'After the Tide';
const browser = await chromium.launch({executablePath: process.env.XNY_BROWSER, args: ['--no-proxy-server']});
try {
  const page = await browser.newPage({viewport: {width: 1440, height: 900}});
  const failures = [];
  page.on('pageerror', failure => failures.push(failure.message));
  page.on('console', message => { if (message.type() === 'error') failures.push(message.text()); });
  await page.goto(address);
  await page.getByRole('heading', {name: title, exact: true}).waitFor();
  const geometry = await page.locator('.xny-audio-library').evaluate(host => {
    const root = host.shadowRoot;
    const rect = selector => root.querySelector(selector).getBoundingClientRect();
    const [main, library, now, player, hero, tracks] = ['main', '.rail', '.now', '.player', '.hero', '.tracks'].map(rect);
    const buttons = root.querySelector('.transport-buttons');
    return {
      moved: now.x < main.x && main.x < library.x && player.y < main.y && tracks.y < hero.y,
      radius: getComputedStyle(root.getElementById('hero')).borderRadius,
      texture: getComputedStyle(host).getPropertyValue('--xny-ui-texture').startsWith('url("data:image/'),
      searchPlacement: root.querySelector('.topbar').dataset.search,
      alignment: getComputedStyle(buttons).justifyContent,
      order: [...buttons.children].map(node => node.id)
    };
  });
  assert.deepEqual(geometry, {moved: true, radius: '6px', texture: true,
    searchPlacement: 'end', alignment: 'flex-end', order: ['previous', 'play', 'next', 'shuffle', 'repeat']});
  if (process.env.XNY_SCREENSHOT) await page.screenshot({path: process.env.XNY_SCREENSHOT, animations: 'disabled'});
  await page.getByRole('button', {name: 'Play mix', exact: true}).click();
  await page.waitForFunction(() => {
    const audio = document.querySelector('.xny-audio-library').shadowRoot.querySelector('audio');
    return !audio.paused && audio.currentTime > .1;
  });
  await page.setViewportSize({width: 390, height: 844});
  await page.getByRole('navigation', {name: 'Mobile navigation'}).waitFor();
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth));
  assert.deepEqual(failures, []);
  console.log('Authored texture, radius, reordering, region geometry, mobile reflow and playback verified.');
} finally {
  await browser.close();
  server?.close();
}
