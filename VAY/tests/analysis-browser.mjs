import assert from 'node:assert/strict';
import {once} from 'node:events';
import {readFile} from 'node:fs/promises';
import {createServer} from 'node:http';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const target = process.argv[2];
if (!target) throw new Error('Provide the compiled Spectra HTML path.');
const bytes = await readFile(target);
const server = createServer(({url},res)=>url==='/' ?
  res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(bytes) : res.writeHead(204).end()).listen(0,'127.0.0.1');
await once(server,'listening');
const pageUrl = 'http://127.0.0.1:'+server.address().port+'/';
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER,args:['--no-proxy-server']});
const errors = [];
const captures = process.env.XNY_SCREENSHOTS;
try {
  const page = await browser.newPage({viewport:{width:1440,height:940}});
  page.on('pageerror', error=>errors.push(error.message));
  page.on('console',message=>{if(message.type()==='error') errors.push(message.text());});
  await page.goto(pageUrl);
  await page.getByRole('heading',{name:'Explore measurements'}).waitFor();
  await page.evaluate(()=>document.fonts.ready);
  await page.getByRole('img',{name:'Pressure_kPa by Elapsed_s'}).waitFor();
  assert.equal(await page.locator('.xny-analysis-chart circle').count(),160);
  if (captures) await page.screenshot({path:resolve(captures,'Spectra-desktop.png'),animations:'disabled'});

  await page.getByRole('combobox',{name:'Y column'}).selectOption('Flow_lps');
  await page.getByRole('img',{name:'Flow_lps by Elapsed_s'}).waitFor();
  const cell = page.getByRole('button',{name:'Edit Flow_lps row 1',exact:true});
  const old = await cell.textContent();
  await cell.click();
  await page.getByRole('textbox',{name:'Flow_lps · row 1'}).fill('33.75');
  await page.getByRole('button',{name:'Save cell'}).click();
  assert.equal(await cell.textContent(),'33.75');
  const output = page.waitForEvent('download');
  await page.getByRole('button',{name:'Export CSV'}).click();
  const csv = await output;
  assert.match(await readFile(await csv.path(),'utf8'),/^Elapsed_s,Pressure_kPa,Flow_lps,Temperature_C,Stage\r\n0,[\d.]+,33\.75,/);
  await page.getByRole('button',{name:'Undo edit'}).click();
  assert.equal(await cell.textContent(),old);
  await page.getByRole('button',{name:'Next',exact:true}).click();
  await page.getByText('Page 2 of 20',{exact:true}).waitFor();
  await page.getByRole('button',{name:'Previous',exact:true}).click();

  const picker = page.locator('input[type=file]');
  await picker.setInputFiles({name:'invalid.csv',mimeType:'text/csv',buffer:Buffer.from('x,y\n1')});
  await page.getByRole('alert').getByText(/Column count differs/).waitFor();
  await picker.setInputFiles({name:'bench.tsv',mimeType:'text/tab-separated-values',buffer:Buffer.from('time\tvalue\n0\t2\n1\t4\n2\t6')});
  await page.getByRole('img',{name:'value by time'}).waitFor();
  const reportResult = page.waitForEvent('download');
  await page.getByRole('button',{name:'Report JSON'}).click();
  const reportFile = await reportResult;
  const report = JSON.parse(await readFile(await reportFile.path(),'utf8'));
  assert.equal(report.rows,3);
  assert.equal(report.summary.mean,4);
  assert.equal(report.fit.slope,2);
  await picker.setInputFiles({name:'bench.json',mimeType:'application/json',buffer:Buffer.from('[{"t":1,"pressure":4},{"t":2,"pressure":6}]')});
  await page.getByRole('img',{name:'pressure by t'}).waitFor();
  for (const width of [320,390,640,720,721,1024,1440]) {
    await page.setViewportSize({width,height:900});
    assert(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth),'viewport '+width);
  }
  const phone = await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2});
  phone.on('pageerror',error=>errors.push(error.message));
  await phone.goto(pageUrl);
  await phone.getByRole('img',{name:'Pressure_kPa by Elapsed_s'}).waitFor();
  await phone.evaluate(()=>document.fonts.ready);
  if (captures) await phone.screenshot({path:resolve(captures,'Spectra-mobile.png'),animations:'disabled'});
  assert.deepEqual(errors,[]);
  console.log('Spectra verified in Chromium: sample, numeric axes, edits, undo, pagination, CSV export, JSON report, TSV and JSON imports, and seven viewport widths.');
} finally {
  await browser.close();
  server.close();
}
