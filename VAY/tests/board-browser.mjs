import assert from 'node:assert/strict';
import {once} from 'node:events';
import {readFile} from 'node:fs/promises';
import {createServer} from 'node:http';
import test from 'node:test';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

async function openBoard(t, mobile = false) {
  const html = await web(parse(await readFile(new URL('../examples/relay.vay', import.meta.url), 'utf8')));
  const server = createServer((request, response) => {
    if (request.url === '/') response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(html);
    else response.writeHead(204).end();
  });
  const ready = once(server, 'listening');
  server.listen(0, '127.0.0.1');
  await ready;
  t.after(() => new Promise(resolve => server.close(resolve)));
  const browser = await chromium.launch({executablePath: process.env.XNY_BROWSER, headless: true});
  t.after(() => browser.close());
  const page = await browser.newPage({viewport: mobile ? {width: 390, height: 840} : {width: 1340, height: 880},
    isMobile: mobile, hasTouch: mobile});
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  await page.goto('http://127.0.0.1:' + server.address().port);
  await page.getByRole('heading', {name: 'Release board'}).waitFor();
  return {page, errors};
}
const cardTitles = lane => lane.locator('.board-card-title').allTextContents();

test('pointer drag, keyboard reorder, undo, editing and persistence', {timeout: 45_000}, async t => {
  const {page, errors} = await openBoard(t);
  const inMotion = page.getByRole('region', {name: 'In motion', exact: true});
  const review = page.getByRole('region', {name: 'Review', exact: true});
  const grip = inMotion.getByRole('button', {name: 'Move Build the motion system'});
  const start = await grip.boundingBox();
  const end = await review.locator('.board-card').first().boundingBox();
  await page.mouse.move(start.x + start.width / 2, start.y + start.height / 2);
  await page.mouse.down();
  await page.mouse.move(end.x + end.width / 2, end.y + 12, {steps: 24});
  await page.locator('.board-ghost').waitFor();
  await review.locator('[data-before="true"]').waitFor();
  await page.mouse.up();
  await page.locator('.board-ghost').waitFor({state: 'detached'});
  assert.equal((await cardTitles(review))[0], 'Build the motion system');
  const moved = review.getByRole('button', {name: 'Move Build the motion system'});
  await moved.focus();
  await page.keyboard.press('Alt+ArrowDown');
  assert.equal((await cardTitles(review))[1], 'Build the motion system');
  await page.getByRole('button', {name: 'Undo', exact: true}).click();
  assert.equal((await cardTitles(review))[0], 'Build the motion system');

  await page.getByRole('button', {name: 'Add card in Shipped', exact: true}).click();
  const dialog = page.getByRole('dialog');
  await dialog.getByLabel('Title').fill('Validate launch checklist');
  await dialog.getByLabel('Note').fill('Owner · quality');
  await dialog.getByLabel('Priority', {exact: true}).selectOption('2');
  await dialog.getByRole('button', {name: 'Save card'}).click();
  await page.reload();
  await review.getByRole('button', {name: 'Build the motion system', exact: true}).waitFor();
  await page.getByRole('button', {name: 'Validate launch checklist', exact: true}).click();
  assert.equal(await dialog.getByLabel('Note').inputValue(), 'Owner · quality');
  await dialog.getByRole('button', {name: 'Delete', exact: true}).click();
  await page.getByRole('button', {name: 'Validate launch checklist', exact: true}).waitFor({state: 'detached'});
  await page.getByRole('button', {name: 'Undo', exact: true}).click();
  await page.getByRole('button', {name: 'Validate launch checklist', exact: true}).waitFor();

  const box = await moved.boundingBox();
  await page.mouse.move(box.x + 8, box.y + 8);
  await page.mouse.down();
  await page.mouse.move(box.x + 40, box.y + 30);
  await page.locator('.board-ghost').waitFor();
  await page.keyboard.press('Escape');
  await page.mouse.up();
  assert.equal((await cardTitles(review))[0], 'Build the motion system');
  assert.deepEqual(errors, []);
});

test('touch drag reorders and moves cards between mobile lanes without page overflow', {timeout: 35_000}, async t => {
  const {page, errors} = await openBoard(t, true);
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true);
  const queue = page.getByRole('region', {name: 'Queue', exact: true});
  const grip = queue.getByRole('button', {name: 'Move Design the onboarding'});
  const from = await grip.boundingBox();
  const to = await queue.locator('.board-card').nth(1).boundingBox();
  const session = await page.context().newCDPSession(page);
  const x = from.x + from.width / 2;
  const y = Math.round(from.y + from.height / 2);
  await session.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [{x, y}]});
  const targetY = Math.round(to.y + to.height - 4);
  for (let step = 1; step <= 12; step++) {
    await session.send('Input.dispatchTouchEvent', {type: 'touchMove',
      touchPoints: [{x, y: Math.round(y + (targetY - y) * step / 12)}]});
  }
  await page.locator('.board-ghost').waitFor();
  await session.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []});
  await page.locator('.board-ghost').waitFor({state: 'detached'});
  assert.deepEqual((await cardTitles(queue)).slice(0, 2), ['Write release notes', 'Design the onboarding']);

  const nextGrip = queue.getByRole('button', {name: 'Move Write release notes'});
  await nextGrip.evaluate(async element => {
    const card = element.closest('.board-card');
    await Promise.allSettled(card.getAnimations().map(animation => animation.finished));
  });
  const cross = await nextGrip.boundingBox();
  const laneScroller = await page.locator('.board-lanes').boundingBox();
  const crossStart = {x: cross.x + cross.width / 2, y: cross.y + cross.height / 2};
  await session.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [crossStart]});
  await session.send('Input.dispatchTouchEvent', {type: 'touchMove',
    touchPoints: [{x: laneScroller.x + laneScroller.width - 3, y: crossStart.y + 24}]});
  await page.locator('.board-ghost').waitFor();
  await page.waitForFunction(() => document.querySelector('.board-lanes').scrollLeft > 155);
  const nextLane = page.getByRole('region', {name: 'In motion', exact: true});
  const nextCard = await nextLane.locator('.board-card').first().boundingBox();
  const release = {x: Math.max(70, Math.min(290, nextCard.x + nextCard.width / 2)), y: nextCard.y + 15};
  await session.send('Input.dispatchTouchEvent', {type: 'touchMove', touchPoints: [release]});
  await nextLane.locator('[data-before="true"]').waitFor();
  await session.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []});
  await nextLane.getByRole('button', {name: 'Write release notes', exact: true}).waitFor();
  assert.deepEqual(errors, []);
});
