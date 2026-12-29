import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import test from 'node:test';
import {chromium} from 'playwright-core';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';
import {multiplyCpu, sampleMatrices} from '../src/matrix.mjs';
import {fontProfiles} from '../src/typography.mjs';

async function fixture(t, {softwareGpu = false, noGpu = false} = {}) {
  const sources = ['@A.Ln{"fa-ir",1}Hd{"فونت پیش‌فرض","متن آزمایشی"}'].concat(fontProfiles.map(({id}) =>
    `@A.Ln{"fa-ir",1}Ty{${id}}Th{7,1,0,2}Hd{"آزمایش شبکه","نمای فارسی"}N{1}Ag{10,3}` +
    'Mt{0,"یک"}Mt{0,"دو"}Mt{0,"سه"}Mt{0,"چهار"}Mt{0,"پنج"}Ge{}'));
  sources.push('@A.Hd{"Compute","Local matrix product"}Mx{384,0,"Matrix workbench"}');
  const pages = await Promise.all(sources.map(source => web(parse(source))));
  const server = createServer((request, response) => {
    const page = pages[Number(request.url.slice(1))];
    if (!page) return response.writeHead(request.url === '/favicon.ico' ? 204 : 404).end();
    response.writeHead(200, {'Content-Type': 'text/html; charset=utf-8'}).end(page);
  });
  const ready = once(server, 'listening');
  server.listen(0, '127.0.0.1');
  await ready;
  t.after(() => new Promise(resolve => server.close(resolve)));
  const args = softwareGpu ? ['--enable-unsafe-webgpu', '--use-angle=swiftshader'] : noGpu ? ['--disable-webgpu'] : [];
  const browser = await chromium.launch({executablePath: process.env.XNY_BROWSER, headless: true, args});
  t.after(() => browser.close());
  const page = await browser.newPage({viewport: {width: 1220, height: 900}});
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  page.on('console', message => { if (message.type() === 'error') errors.push(message.text()); });
  async function open(path) {
    const response = await page.goto('http://127.0.0.1:' + server.address().port + '/' + path);
    assert.equal(response.status(), 200);
    await page.locator('#root > main').waitFor();
  }
  return {page, open, errors, matrixIndex: pages.length - 1};
}

test('standalone Persian fonts load offline and adaptive grids cap column count', {timeout: 45_000}, async t => {
  const {page, open, errors} = await fixture(t);
  await open(0);
  assert.equal(await page.locator('html').getAttribute('lang'), 'fa-ir');
  assert.equal(await page.locator('main').getAttribute('data-xny-font'), 'vazirmatn');
  for (const {id, key} of fontProfiles) {
    await open(id);
    assert.equal(await page.locator('main').getAttribute('data-xny-font'), key);
    assert.equal(await page.evaluate(async () => (await document.fonts.load('400 20px "XNY Text"', 'آب‌نما')).length > 0), true);
  }
  const columns = () => page.locator('.xny-adaptive-grid').evaluate(
    grid => getComputedStyle(grid).gridTemplateColumns.split(' ').length);
  assert.equal(await columns(), 3);
  await page.setViewportSize({width: 390, height: 840});
  assert.ok(await columns() < 3);
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true);
  assert.deepEqual(errors, []);
});

async function downloadMatrix(page) {
  const wait = page.waitForEvent('download');
  await page.getByRole('button', {name: 'Download full CSV result'}).click();
  const stream = await (await wait).createReadStream();
  let csv = '';
  for await (const chunk of stream) csv += chunk;
  return csv.trimEnd();
}

async function runMatrix(page, selected, status) {
  await page.getByLabel('Compute engine').selectOption(selected);
  await page.getByRole('button', {name: 'Multiply matrices'}).click();
  const report = page.getByRole('status').filter({hasText: status});
  await report.waitFor({timeout: 25_000});
  return report.textContent();
}

test('compiled matrix workbench runs CPU, downloads results and falls back without WebGPU', {timeout: 45_000}, async t => {
  const {page, open, errors, matrixIndex} = await fixture(t, {noGpu: true});
  await open(matrixIndex);
  const duration = await runMatrix(page, 'cpu', /^CPU/);
  const {left, right, size} = sampleMatrices(384);
  const expected = multiplyCpu(left, right, size)[0];
  assert.equal(Number(await page.locator('.xny-matrix-preview td').first().textContent()), expected);
  await runMatrix(page, 'auto', /^CPU/);
  await page.getByText('WebGPU was unavailable. The calculation ran on CPU.', {exact: true}).waitFor();
  const csv = await downloadMatrix(page);
  assert.equal(csv.split('\n').length, 384);
  assert.equal(Number(csv.split(',')[0]), expected);
  await page.getByLabel('Left matrix').setInputFiles({
    name: 'left.csv', mimeType: 'text/csv', buffer: Buffer.from('1,2\n3,4')
  });
  await page.getByLabel('Right matrix').setInputFiles({
    name: 'right.csv', mimeType: 'text/csv', buffer: Buffer.from('5,6\n7,8')
  });
  await runMatrix(page, 'cpu', /^CPU/);
  assert.equal(await downloadMatrix(page), '19,22\n43,50');
  assert.deepEqual(errors, []);
  t.diagnostic(duration);
});

test('WebGPU matches CPU with partial tiles and runs the larger sample', {
  timeout: 55_000, skip: process.env.XNY_GPU_TEST !== '1'
}, async t => {
  const {page, open, errors, matrixIndex} = await fixture(t, {softwareGpu: true});
  await open(matrixIndex);
  await page.getByLabel('Sample dimension').fill('19');
  await runMatrix(page, 'cpu', /^CPU/);
  const cpu = await downloadMatrix(page);
  await runMatrix(page, 'gpu', /^WebGPU/);
  assert.equal(await downloadMatrix(page), cpu);

  await page.getByLabel('Sample dimension').fill('384');
  const duration = await runMatrix(page, 'gpu', /^WebGPU/);
  const {left, right, size} = sampleMatrices(384);
  assert.equal(Number(await page.locator('.xny-matrix-preview td').first().textContent()), multiplyCpu(left, right, size)[0]);
  assert.deepEqual(errors, []);
  t.diagnostic(duration);
});
