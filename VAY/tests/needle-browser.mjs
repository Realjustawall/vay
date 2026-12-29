import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const html = await readFile(process.argv[2]);
const clip = await readFile(process.argv[3]);
const server = createServer((request,response) => {
  if (new URL(request.url,'http://127.0.0.1').pathname === '/') {
    response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(html);
  } else response.writeHead(204).end();
}).listen(0,'127.0.0.1');
await once(server,'listening');
const browser = await chromium.launch({executablePath:process.env.XNY_BROWSER,args:['--no-proxy-server']});
const errors=[];
const captures=process.env.XNY_SCREENSHOTS;
const stem=process.env.XNY_SCREENSHOT_STEM ?? 'Needle';
const simulateAndroid=process.env.XNY_ANDROID_BRIDGE_TEST === '1';
try {
  const page=await browser.newPage({viewport:{width:1440,height:1080}});
  page.setDefaultTimeout(15000);
  if (simulateAndroid) await page.addInitScript(()=>{
    window.focusEvents=[];
    window.XnyAudio={
      requestFocus(){ window.focusEvents.push('request'); return true; },
      releaseFocus(){ window.focusEvents.push('release'); }
    };
  });
  page.on('pageerror',error=>errors.push(error.message));
  page.on('console',message=>{if(message.type()==='error') errors.push(message.text());});
  await page.goto('http://127.0.0.1:'+server.address().port+'/');
  await page.getByRole('button',{name:'Play Still Glass'}).waitFor();
  const playButton=page.getByRole('button',{name:'Play',exact:true});
  if (await playButton.getAttribute('data-xty-icon-mode') !== null) {
    assert.equal(await playButton.textContent(),'');
    assert.equal(await playButton.locator('.deck-glyph').getAttribute('data-glyph'),'play');
  }
  await page.locator('img:visible').evaluateAll(imgs=>Promise.all(imgs.map(img=>img.decode())));
  if(captures) await page.screenshot({path:resolve(captures,stem+'-desktop.png'),fullPage:true,animations:'disabled'});

  const dock = page.locator('[data-xny-el~="transport"]');
  async function playing(title) {
    await dock.locator('[data-xny-el~="now-title"]').getByText(title,{exact:true}).waitFor();
    await page.getByRole('button',{name:'Pause',exact:true}).waitFor();
    await page.waitForFunction(()=>Number(document.querySelector('[data-xny-el~="seek"]').max)>20);
  }

  await page.getByRole('button',{name:'Play session'}).click();
  await playing('Still Glass');
  if (simulateAndroid) {
    assert.ok(await page.evaluate(()=>window.focusEvents.includes('request')));
    await page.evaluate(()=>window.dispatchEvent(new Event('xty:pause-audio')));
    await page.getByRole('button',{name:'Play',exact:true}).waitFor();
    assert.ok(await page.evaluate(()=>window.focusEvents.includes('release')));
    await page.getByRole('button',{name:'Play',exact:true}).click();
    await playing('Still Glass');
  }
  await page.waitForFunction(()=>Number(document.querySelector('[data-xny-el~="seek"]').value)>.2);
  await page.getByRole('button',{name:'Pause',exact:true}).click();
  await page.getByRole('slider',{name:'Playback position'}).fill('8');
  assert.equal(await page.getByRole('slider',{name:'Playback position'}).inputValue(),'8');
  const expand = page.getByRole('button',{name:'Open now playing'});
  if (await expand.count()) {
    await expand.click();
    const sheet = page.getByRole('dialog',{name:'Now playing'});
    const centered = await sheet.evaluate(node => {
      const rect=node.getBoundingClientRect();
      return Math.abs(rect.left+rect.width/2-innerWidth/2)<2 &&
        Math.abs(rect.top+rect.height/2-innerHeight/2)<2;
    });
    assert.equal(centered,true);
    assert.equal(await sheet.getByRole('slider',{name:'Playback position'}).inputValue(),'8');
    assert.match(await sheet.locator('.deck-now-image').getAttribute('src'),/^data:image/);
    await sheet.getByRole('slider',{name:'Playback position'}).fill('9');
    await sheet.getByRole('slider',{name:'Volume'}).fill('0.45');
    if (captures) await page.screenshot({path:resolve(captures,stem+'-player.png'),animations:'disabled'});
    await page.keyboard.press('Escape');
    await sheet.waitFor({state:'hidden'});
    assert.equal(await dock.getByRole('slider',{name:'Playback position'}).inputValue(),'9');
    assert.equal(await dock.getByRole('slider',{name:'Volume'}).inputValue(),'0.45');
  }
  await page.getByRole('slider',{name:'Volume'}).fill('0.4');
  await page.getByRole('button',{name:'Mute',exact:true}).click();
  assert.equal(await page.getByRole('button',{name:'Unmute',exact:true}).getAttribute('aria-pressed'),'true');
  await page.getByRole('button',{name:'Repeat off'}).click();
  await page.getByRole('button',{name:'Repeat one'}).click();
  await page.getByRole('button',{name:'Repeat all'}).click();
  await page.getByRole('button',{name:'Shuffle',exact:true}).click();
  assert.equal(await page.getByRole('button',{name:'Shuffle',exact:true}).getAttribute('aria-pressed'),'true');
  await page.getByRole('button',{name:'Shuffle',exact:true}).click();

  await page.getByRole('button',{name:'Queue Soft Relay'}).click();
  await page.getByRole('button',{name:'Queue Cobalt Floor'}).click();
  await page.getByRole('button',{name:'Move up Cobalt Floor'}).click();
  assert.equal(await page.locator('.deck-queue-title strong').first().textContent(),'Cobalt Floor');
  await page.getByRole('button',{name:'Play queued Cobalt Floor'}).click();
  await playing('Cobalt Floor');
  await page.getByRole('button',{name:'Next',exact:true}).click();
  await playing('Soft Relay');
  await page.getByRole('slider',{name:'Playback position'}).fill('23.85');
  await playing('Cobalt Floor');
  await page.getByRole('button',{name:'Pause',exact:true}).click();
  await page.getByRole('button',{name:'History',exact:true}).click();
  await page.getByRole('button',{name:'Play Soft Relay'}).waitFor();
  await page.getByRole('button',{name:'Library',exact:true}).click();

  await page.getByRole('button',{name:'Favorite Still Glass'}).click();
  await page.getByRole('button',{name:'Favorites',exact:true}).click();
  await page.getByRole('button',{name:'Play Still Glass'}).waitFor();
  assert.equal(await page.getByRole('button',{name:'Play Soft Relay'}).count(),0);
  await page.getByRole('button',{name:'Manage',exact:true}).click();
  const panel=page.getByRole('dialog',{name:'Manage playlists'});
  await panel.getByRole('textbox',{name:'Playlist name'}).fill('Evening cuts');
  await panel.getByRole('button',{name:'Create',exact:true}).click();
  await page.keyboard.press('Escape');
  await page.getByRole('button',{name:'Library',exact:true}).click();
  await page.getByRole('button',{name:'Add Still Glass to playlist'}).click();
  await page.getByRole('button',{name:'Open playlist Evening cuts'}).click();
  await page.getByRole('button',{name:'Play Still Glass'}).waitFor();
  if (captures) await page.screenshot({path:resolve(captures,stem+'-playlists.png'),animations:'disabled'});
  await page.getByRole('button',{name:'Play Still Glass'}).click();
  await playing('Still Glass');
  await page.getByRole('slider',{name:'Playback position'}).fill('7');
  await page.getByRole('button',{name:'Pause',exact:true}).click();
  await page.reload();
  await page.waitForFunction(()=>Number(document.querySelector('[data-xny-el~="seek"]')?.value)>=6.9);
  await page.getByRole('button',{name:'Open playlist Evening cuts'}).click();
  await page.getByRole('button',{name:'Play Still Glass'}).waitFor();
  assert.equal(await page.getByRole('slider',{name:'Volume'}).inputValue(),'0.4');

  await page.getByRole('button',{name:'Manage',exact:true}).click();
  await panel.getByRole('textbox',{name:'Playlist name'}).fill('Night desk');
  await panel.getByRole('button',{name:'Rename selected'}).click();
  await page.keyboard.press('Escape');
  await page.getByRole('button',{name:'Open playlist Night desk'}).click();
  await page.getByRole('button',{name:'Remove Still Glass from playlist'}).click();
  await page.getByText('No matching tracks.').waitFor();
  await page.getByRole('button',{name:'Manage',exact:true}).click();
  await panel.getByRole('button',{name:'Delete selected'}).click();
  await page.keyboard.press('Escape');
  assert.equal(await page.getByRole('button',{name:'Open playlist Night desk'}).count(),0);

  await page.getByRole('searchbox',{name:'Search tracks'}).fill('broken beat');
  assert.equal(await page.locator('.deck-track').count(),1);
  await page.getByRole('button',{name:'Play Soft Relay'}).waitFor();
  await page.getByRole('searchbox',{name:'Search tracks'}).fill('');
  await page.locator('.deck-file').setInputFiles({name:'Local recording.mp3',mimeType:'audio/mpeg',buffer:clip});
  await page.getByRole('button',{name:'Play Local recording'}).click();
  await playing('Local recording');
  await page.getByRole('button',{name:'Pause',exact:true}).click();

  await page.reload();
  await page.getByRole('button',{name:'Play Still Glass'}).waitFor();
  for (const width of [320,390,565,566,768,861,1024,1440]) {
    await page.setViewportSize({width,height:900});
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth <= window.innerWidth),'Overflow at '+width);
    if (width===390 && await page.getByRole('button',{name:'Import audio'}).getAttribute('data-xty-icon-mode')==='2') {
      assert.equal(await page.getByRole('button',{name:'Import audio'}).locator('[data-xty-icon-label]').isVisible(),false);
    }
    if (width === 390 && captures) {
      await page.screenshot({path:resolve(captures,stem+'-mobile.png'),animations:'disabled'});
      if (await expand.count()) {
        await expand.click();
        const mobileSheet = page.getByRole('dialog',{name:'Now playing'});
        await mobileSheet.getByRole('button',{name:'Shuffle'}).waitFor();
        assert.ok(await mobileSheet.evaluate(node => Math.abs(node.getBoundingClientRect().bottom-innerHeight)<2));
        await page.screenshot({path:resolve(captures,stem+'-mobile-player.png'),animations:'disabled'});
        await page.keyboard.press('Escape');
      }
    }
  }
  assert.deepEqual(errors,[]);
  console.log('Needle verified in Chromium: audio playback, seek and volume, queue editing, history, favorites, playlist CRUD, local import and eight viewport widths.');
} finally {
  await browser.close();
  await new Promise(resolve=>server.close(resolve));
}
