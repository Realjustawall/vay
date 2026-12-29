import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const target = process.argv[2];
if (!target) throw new Error('Provide the compiled Headland HTML path.');
const bytes = await readFile(target);
const server = createServer(({url}, res) => url === '/' ?
  res.writeHead(200, {'Content-Type':'text/html; charset=utf-8'}).end(bytes) :
  res.writeHead(204).end()).listen(0,'127.0.0.1');
await once(server,'listening');
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER, args:['--no-proxy-server']});
const errors = [];
const captures = process.env.XNY_SCREENSHOTS;
try {
  const page = await browser.newPage({viewport:{width:1440,height:1160}});
  page.on('pageerror', error => errors.push(error.message));
  page.on('console', message => {
    if (message.type() === 'error') errors.push(message.text());
  });
  const base = 'http://127.0.0.1:' + server.address().port + '/';
  await page.goto(base);
  await page.getByRole('heading',{name:'Where the tide turns.'}).waitFor();
  await page.evaluate(() => document.fonts.ready);
  const chart = page.getByRole('region',{name:'Water level',exact:true});
  await chart.getByRole('img').waitFor();
  const archive = page.getByRole('region',{name:'Field archive',exact:true});
  await archive.locator('img').evaluate(image => image.decode());
  assert.equal(await page.getByRole('navigation',{name:'Pages',exact:true})
    .getByRole('button',{name:'Field archive'}).evaluate(button => getComputedStyle(button).whiteSpace),'nowrap');
  if (captures) await page.screenshot({path:resolve(captures,'Headland-desktop.png'),fullPage:true,animations:'disabled'});

  await chart.getByRole('img').focus();
  await page.keyboard.press('Home');
  await chart.getByRole('status').getByText('Hour UTC 0',{exact:true}).waitFor();
  await page.keyboard.press('ArrowRight');
  await chart.getByRole('status').getByText('Hour UTC 1',{exact:true}).waitFor();
  await chart.getByRole('button',{name:'Last 12'}).click();
  await chart.getByText('Hour UTC · 12 observations',{exact:true}).waitFor();
  await chart.getByRole('button',{name:'Offshore (m)'}).click();
  assert.equal(await chart.getByRole('button',{name:'Offshore (m)'}).getAttribute('aria-pressed'),'false');
  await chart.getByRole('button',{name:'Offshore (m)'}).click();
  await chart.getByRole('button',{name:'All',exact:true}).click();

  await archive.getByRole('button',{name:'shore-study.mp4'}).click();
  const video = archive.locator('video');
  await video.waitFor();
  await video.evaluate(player => player.play());
  await page.waitForFunction(() => document.querySelector('.xny-preview video')?.currentTime > .1);
  await video.evaluate(player => player.pause());
  await archive.getByRole('button',{name:'tide.csv'}).click();
  await archive.getByRole('columnheader',{name:'Offshore (m)'}).waitFor();
  await archive.getByRole('button',{name:'field-note.pdf'}).click();
  const pdf = archive.getByRole('link',{name:'Open PDF in viewer'});
  assert.match(await pdf.getAttribute('href'), /^blob:/);
  const download = page.waitForEvent('download');
  await archive.getByRole('link',{name:'Download file'}).click();
  const downloaded = await download;
  assert.equal(downloaded.suggestedFilename(),'field-note.pdf');
  assert.equal((await readFile(await downloaded.path())).subarray(0,5).toString(),'%PDF-');

  const files = await page.evaluateHandle(() => {
    const data = new DataTransfer();
    data.items.add(new File(['x\ty\n1\t2'], 'drop.tsv', {type:'text/tab-separated-values'}));
    return data;
  });
  await archive.dispatchEvent('drop',{dataTransfer:files});
  await archive.getByRole('columnheader',{name:'y'}).waitFor();
  const picker = archive.locator('input[type=file]');
  await picker.setInputFiles({name:'sample.html',mimeType:'text/html',buffer:Buffer.from('<script>window.injected=true</script>')});
  await archive.getByText('<script>window.injected=true</script>',{exact:true}).waitFor();
  assert.equal(await page.evaluate(() => window.injected),undefined);
  const wave = Buffer.alloc(8044);
  wave.write('RIFF',0); wave.writeUInt32LE(wave.length-8,4); wave.write('WAVEfmt ',8);
  wave.writeUInt32LE(16,16); wave.writeUInt16LE(1,20); wave.writeUInt16LE(1,22);
  wave.writeUInt32LE(8000,24); wave.writeUInt32LE(8000,28); wave.writeUInt16LE(1,32);
  wave.writeUInt16LE(8,34); wave.write('data',36); wave.writeUInt32LE(8000,40); wave.fill(128,44);
  await picker.setInputFiles({name:'silent.wav',mimeType:'audio/wav',buffer:wave});
  await archive.locator('audio').evaluate(audio => audio.play());
  await page.waitForFunction(() => document.querySelector('.xny-preview audio')?.currentTime > .05);
  await picker.setInputFiles({name:'sample.zip',mimeType:'application/zip',buffer:Buffer.from('PK')});
  await archive.getByText('Preview is unavailable for this format.').waitFor();

  const nav = page.getByRole('navigation',{name:'Pages',exact:true});
  await nav.getByRole('button',{name:'Overview'}).focus();
  await page.keyboard.press('End');
  assert.equal(await page.evaluate(() => document.activeElement.textContent),'Method');
  await page.keyboard.press('Enter');
  await page.getByRole('heading',{name:'Method & sources'}).waitFor();
  const bars = page.getByRole('region',{name:'Hourly shoreline depth'}).locator('g[clip-path] g rect');
  assert.equal(await bars.count(),24);
  await page.getByRole('button',{name:'Fullscreen navigation',exact:true}).click();
  const dialog = page.getByRole('dialog',{name:'Fullscreen navigation'});
  await dialog.getByRole('button',{name:'Field archive'}).click();
  await page.getByRole('heading',{name:'Reference material'}).waitFor();
  if (captures) {
    const media = page.getByRole('region',{name:'Reference material'});
    await media.getByRole('button',{name:'shore-study.mp4'}).click();
    await media.locator('video').evaluate(async player => {
      await player.play();
      player.pause();
    });
    await page.screenshot({path:resolve(captures,'Headland-media.png'),animations:'disabled'});
  }
  await page.getByRole('button',{name:'Navigation position'}).click();
  await page.getByRole('combobox',{name:'Navigation placement'}).selectOption('left');
  assert.equal(await page.locator('.xny-nav-shell').getAttribute('data-position'),'left');
  await page.getByRole('combobox',{name:'Navigation placement'}).selectOption('top');

  for (const width of [320,390,640,736,737,850,851,1024,1440]) {
    await page.setViewportSize({width,height:900});
    await page.reload();
    await page.getByRole('heading',{name:'Where the tide turns.'}).waitFor();
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth),
      'Horizontal overflow at ' + width + ' CSS px.');
    if (width === 390) {
      await page.getByRole('button',{name:'Expand navigation'}).click();
      await page.getByRole('button',{name:'Minimize navigation'}).waitFor();
      await page.getByRole('button',{name:'Minimize navigation'}).click();
      if (captures) await page.screenshot({path:resolve(captures,'Headland-mobile.png'),fullPage:true,animations:'disabled'});
    }
  }
  assert.deepEqual(errors,[]);
  console.log('Headland Chromium passed line and bar charts, video, audio, tables, PDF download, file drops, safe text, navigation and nine widths.');
} finally {
  await browser.close();
  await new Promise(resolve => server.close(resolve));
}
