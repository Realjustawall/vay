import assert from 'node:assert/strict';
import {once} from 'node:events';
import {readFile} from 'node:fs/promises';
import {createServer} from 'node:http';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';
import {parse} from '../src/language.mjs';
import {web} from '../src/build.mjs';

const file = process.argv[2];
if (!file) throw new Error('Provide the compiled Contour file.');
const html = await readFile(file);
const full = await web(parse('@A.Cn{}Iu{"view","intro","memory"}Ib{"view","Open notes","view","notes"}' +
  'Ig{"section","report","view","notes"}Io{"open","Read","report"}Ge{}' +
  'Id{"panel","report","Report","center"}El{"p","","This is the report"}Ge{}Pv{"Standalone viewer",""}'));
const server = createServer((request,response) => {
  const path = new URL(request.url,'http://127.0.0.1').pathname;
  if (path === '/' || path === '/full') {
    response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(path === '/' ? html : full);
  } else response.writeHead(204).end();
}).listen(0,'127.0.0.1');
await once(server,'listening');
const origin = 'http://127.0.0.1:' + server.address().port;
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER,args:['--no-proxy-server']});
const errors = [];
const captures = process.env.XNY_SCREENSHOTS;
try {
  async function checkHeading(page) {
    const rects = await page.getByRole('heading',{name:'Architecture in section.'}).evaluate(node => {
      const firstWord = document.createRange();
      firstWord.setStart(node.firstChild,0);
      firstWord.setEnd(node.firstChild,'Architecture'.length);
      return firstWord.getClientRects().length;
    });
    assert.equal(rects,1,'The headline word must fit on one line.');
  }

  const page = await browser.newPage({viewport:{width:1440,height:1040}});
  page.setDefaultTimeout(12000);
  page.on('pageerror',error => errors.push(error.message));
  page.on('console',message => { if (message.type() === 'error') errors.push(message.text()); });
  await page.goto(origin);
  await page.getByRole('heading',{name:'Architecture in section.'}).waitFor();
  await checkHeading(page);
  await page.locator('.xny-program-image img:visible').evaluateAll(images => Promise.all(images.map(image => image.decode())));
  if (captures) await page.screenshot({path:resolve(captures,'Contour-desktop.png'),fullPage:true,animations:'disabled'});

  await page.getByRole('button',{name:'List',exact:true}).click();
  assert.equal(await page.locator('main').getAttribute('data-xty-state-layout'),'list');
  await page.reload();
  await page.getByRole('button',{name:'List',exact:true,pressed:true}).waitFor();
  await page.getByRole('button',{name:'Tiles',exact:true}).click();

  const index = page.getByRole('button',{name:'Index',exact:true});
  await index.click();
  assert.equal(new URL(page.url()).searchParams.get('xny-view'),'index');
  await page.getByRole('heading',{name:'Collection index'}).waitFor();
  await page.goBack();
  await page.getByRole('heading',{name:'Architecture in section.'}).waitFor();
  await page.goForward();
  await page.getByRole('heading',{name:'Collection index'}).waitFor();
  await page.reload();
  await page.getByRole('heading',{name:'Collection index'}).waitFor();

  const show = page.getByRole('button',{name:'01 / Split-level atrium',exact:true});
  await show.click();
  const dialog = page.getByRole('dialog',{name:'Split-level atrium',exact:true});
  await dialog.waitFor();
  const close = dialog.getByRole('button',{name:'Close panel'});
  assert.equal(await close.evaluate(button => button === document.activeElement),true);
  if (captures) await page.screenshot({path:resolve(captures,'Contour-panel.png'),animations:'disabled'});
  await dialog.getByRole('button',{name:'Save this study'}).click();
  await dialog.getByRole('button',{name:'Remove saved study'}).waitFor();
  await page.keyboard.press('Escape');
  await dialog.waitFor({state:'hidden'});
  assert.equal(await show.evaluate(button => button === document.activeElement),true);
  await page.getByText('Saved in this browser: Split-level atrium').waitFor();
  await page.reload();
  await page.getByText('Saved in this browser: Split-level atrium').waitFor();

  await page.getByRole('button',{name:'About',exact:true}).click();
  const about = page.getByRole('dialog',{name:'About Contour'});
  await about.getByRole('button',{name:'Dark'}).click();
  assert.equal(await page.locator('main').getAttribute('data-xty-state-tone'),'ink');
  await about.getByRole('button',{name:'Close panel'}).click();
  await page.reload();
  assert.equal(await page.locator('main').getAttribute('data-xty-state-tone'),'ink');
  await page.getByRole('button',{name:'About',exact:true}).click();
  await about.getByRole('button',{name:'Light'}).click();
  await about.getByRole('button',{name:'Close panel'}).click();
  await page.getByRole('button',{name:'Collection',exact:true}).click();

  for (const width of [320,390,540,561,768,861,1024,1440]) {
    await page.setViewportSize({width,height:900});
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth),
      'Horizontal overflow at ' + width + ' CSS px.');
    await checkHeading(page);
    if (width === 390 && captures) {
      await page.screenshot({path:resolve(captures,'Contour-mobile.png'),fullPage:true,animations:'disabled'});
    }
  }

  await page.goto(origin + '/?xny-view=invalid');
  await page.getByRole('heading',{name:'Architecture in section.'}).waitFor();
  await page.goto(origin + '/full');
  await page.getByRole('button',{name:'Open notes'}).click();
  await page.getByRole('button',{name:'Read'}).click();
  const report = page.getByRole('dialog',{name:'Report'});
  await report.getByText('This is the report').waitFor();
  await page.keyboard.press('Escape');
  await report.waitFor({state:'hidden'});
  assert.deepEqual(errors,[]);
  console.log('Contour passed deep links, history, saved state, theme, modal focus, two renderers and eight widths.');
} finally {
  await browser.close();
  await new Promise(resolve => server.close(resolve));
}
