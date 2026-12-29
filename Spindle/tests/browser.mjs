import assert from 'node:assert/strict';
import {createServer} from 'node:http';
import {once} from 'node:events';
import {readFile,mkdir} from 'node:fs/promises';
import {resolve} from 'node:path';
import {createRequire} from 'node:module';
const require=createRequire(new URL('../../VAY/package.json',import.meta.url));
const {chromium}=require('playwright-core');
const html=await readFile(new URL('../dist/spindle.html',import.meta.url));
const server=createServer((request,response)=>{
  response.setHeader('content-type','text/html; charset=utf-8');
  response.end(request.url==='/'?html:'');
}).listen(0,'127.0.0.1');
await once(server,'listening');
const origin='http://127.0.0.1:'+server.address().port;
const browser=await chromium.launch({executablePath:process.env.XNY_BROWSER??'/usr/bin/chromium',args:['--no-proxy-server']});
const output=process.env.XNY_SCREENSHOTS;
if(output)await mkdir(output,{recursive:true});
const errors=[];
const external=[];
const selector=name=>'[data-xny-el~="'+name+'"]';
const page=await browser.newPage({viewport:{width:1440,height:960}});
page.setDefaultTimeout(7500);
await page.addInitScript(()=>{
  window.spindleMedia=[];
  const AudioConstructor=window.Audio;
  window.Audio=function(...args){
    const audio=new AudioConstructor(...args);
    window.spindleMedia.push(audio);
    return audio;
  };
});
page.on('pageerror',error=>errors.push(error.message));
try {
  await page.route('**/*',route=>{
    if(route.request().url().startsWith(origin))return route.continue();
    external.push(route.request().url());
    return route.abort();
  });
  await page.goto(origin);
  const list=page.getByRole('listbox',{name:'Track results'});
  const track=name=>list.getByRole('option').filter({hasText:name});
  const header=page.locator(selector('mast'));
  const settings=page.getByRole('dialog',{name:'Settings'});
  const action=label=>page.getByRole('button',{name:label,exact:true});
  await track('Still Glass').waitFor();
  assert.equal(await list.getByRole('option').count(),3);
  assert.deepEqual(errors,[]);
  if(output)await page.screenshot({path:resolve(output,'Spindle-desktop.png'),animations:'disabled'});
  const grip=page.getByRole('separator',{name:'Resize library sidebar'});
  await grip.press('ArrowRight');
  assert.equal(await grip.getAttribute('aria-valuenow'),'228');
  await grip.press('ArrowLeft');
  await action('Play release').click();
  await action('Pause').waitFor();
  await page.waitForFunction(()=>Number(document.querySelector('[data-xny-el~="seek"]').value)>0.2);
  await page.locator(selector('seek')).fill('8');
  await page.waitForFunction(()=>Number(document.querySelector('[data-xny-el~="seek"]').value)>=7.9);
  await action('Pause').click();
  await action('Favorite current track').first().click();
  await action('Favorites').click();
  await track('Still Glass').waitFor();
  assert.equal(await list.getByRole('option').count(),1);
  await action('All tracks').click();
  await track('Soft Relay').getByRole('button',{name:'Track options'}).click();
  await page.getByRole('dialog',{name:'Track options'}).getByRole('button',{name:'Add to queue',exact:true}).click();
  await track('Cobalt Floor').getByRole('button',{name:'Track options'}).click();
  await page.getByRole('dialog',{name:'Track options'}).getByRole('button',{name:'Add to queue',exact:true}).click();
  await action('Queue').click();
  const drawer=page.locator(selector('drawer-body'));
  const first=drawer.locator('.queue-item').first();
  const second=drawer.locator('.queue-item').nth(1);
  await first.dragTo(second);
  await page.waitForFunction(()=>document.querySelector('.queue-item')?.textContent.includes('Cobalt Floor'));
  await action('Next track').click();
  await page.waitForFunction(()=>document.querySelector('[data-xny-el~="now-title"]')?.textContent==='Cobalt Floor');
  await action('Pause').click();
  await action('Lyrics').click();
  await action('Edit lyrics').click();
  await drawer.getByRole('textbox',{name:'Lyrics'}).fill('[00:01.00]Test line one\n[00:04.00]Test line two');
  await action('Save lyrics').click();
  await action('Test line two').click();
  await page.waitForFunction(()=>document.querySelector('.lyrics-flow [aria-current=true]')?.textContent==='Test line two');
  await action('Close panel').click();
  if(output){
    await action('Now playing').click();
    await page.screenshot({path:resolve(output,'Spindle-playing.png'),animations:'disabled'});
    await action('Close panel').click();
  }
  await action('Settings').click();
  await settings.getByRole('combobox',{name:'Crossfade'}).selectOption('2');
  await page.keyboard.press('Escape');
  await action('Listen now').click();
  await action('Play release').click();
  await action('Pause').waitFor();
  await page.locator(selector('seek')).fill('22.6');
  await page.waitForFunction(()=>window.spindleMedia.filter(audio=>!audio.paused&&!audio.ended).length===2);
  await page.waitForFunction(()=>window.spindleMedia.filter(audio=>!audio.paused&&!audio.ended).length===1);
  await action('Pause').click();

  await action('Create playlist').click();
  const playlist=page.getByRole('dialog',{name:'Playlist'});
  await playlist.getByRole('textbox',{name:'Playlist name'}).fill('Night listening');
  await action('Save playlist').click();
  await action('All tracks').click();
  await track('Still Glass').getByRole('button',{name:'Track options'}).click();
  await page.getByRole('dialog',{name:'Track options'}).getByRole('button',{name:'Add to playlist',exact:true}).click();
  await action('Night listening').click();
  await track('Still Glass').waitFor();
  assert.equal(await list.getByRole('option').count(),1);

  await header.getByRole('searchbox').fill('relay');
  await header.getByRole('searchbox').press('Enter');
  await track('Soft Relay').waitFor();
  assert.equal(await list.getByRole('option').count(),1);
  await action('Clear search').click();
  await action('relay').waitFor();
  await action('Albums').click();
  await action('Go back').click();
  await action('relay').waitFor();
  await action('Go forward').click();
  await action('Late Circuit').click();
  await track('Still Glass').waitFor();

  const [fileChooser]=await Promise.all([page.waitForEvent('filechooser'),action('Import audio').click()]);
  const source=await readFile(new URL('../assets/glass.mp3',import.meta.url));
  await fileChooser.setFiles({name:'Imported sample.mp3',mimeType:'audio/mpeg',buffer:source});
  await page.waitForFunction(()=>document.querySelector('[data-xny-el~="view-count"]')?.textContent==='4 tracks');
  const persisted=await page.evaluate(()=>new Promise((resolve,reject)=>{
    const req=indexedDB.open('spindle-library',1);
    req.onerror=reject;
    req.onsuccess=()=>{
      const count=req.result.transaction('tracks').objectStore('tracks').count();
      count.onsuccess=()=>{req.result.close();resolve(count.result)};
      count.onerror=reject;
    };
  }));
  assert.equal(persisted,1);
  await action('Settings').click();
  await settings.getByRole('combobox',{name:'Playback speed'}).selectOption('1.5');
  await settings.getByRole('combobox',{name:'Crossfade'}).selectOption('2');
  await settings.getByRole('combobox',{name:'Language'}).selectOption('fa');
  assert.equal(await page.locator('#root').getAttribute('dir'),'rtl');
  await page.keyboard.press('Escape');
  if(output){
    await page.getByRole('button',{name:'اکنون گوش کن',exact:true}).click();
    await page.screenshot({path:resolve(output,'Spindle-rtl.png'),animations:'disabled'});
  }
  await page.reload();
  await page.getByRole('button',{name:'همهٔ قطعه‌ها',exact:true}).click();
  await page.waitForFunction(()=>document.querySelector('[data-xny-el~="view-count"]')?.textContent.startsWith('۴'));
  assert.equal(await page.locator('#root').getAttribute('dir'),'rtl');
  await page.getByRole('button',{name:'تنظیمات',exact:true}).click();
  const persianSettings=page.locator(selector('settings-dialog'));
  assert.equal(await persianSettings.getByRole('combobox',{name:'سرعت پخش'}).inputValue(),'1.5');
  await persianSettings.getByRole('combobox',{name:'زبان'}).selectOption('en');
  await page.keyboard.press('Escape');
  await action('Listen now').click();
  for(const [width,height] of [[320,740],[390,844],[720,900],[1024,800],[1280,720],[1366,768],[1920,1080],[2560,1440],[3840,2160]]) {
    await page.setViewportSize({width,height});
    await page.evaluate(()=>new Promise(requestAnimationFrame));
    const geometry=await page.evaluate(()=>{
      const body=document.querySelector('[data-xny-el~="dock"]').getBoundingClientRect();
      return {scroll:document.documentElement.scrollWidth,top:body.top,bottom:body.bottom};
    });
    assert.ok(geometry.scroll<=width,'Horizontal overflow at '+width);
    assert.ok(geometry.top>0 && Math.abs(geometry.bottom-height)<1,'Playback dock at '+width);
  }
  const mobile=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2,reducedMotion:'reduce'});
  mobile.on('pageerror',error=>errors.push(error.message));
  await mobile.goto(origin);
  await mobile.getByRole('button',{name:'Play release',exact:true}).waitFor();
  if(output)await mobile.screenshot({path:resolve(output,'Spindle-mobile.png'),animations:'disabled'});
  await mobile.getByRole('button',{name:'Play release',exact:true}).tap();
  await mobile.getByRole('button',{name:'Pause',exact:true}).waitFor();
  assert.deepEqual(errors,[]);
  assert.deepEqual(external,[]);
  console.log('Spindle Chromium passed real audio, seek, two-channel crossfade, queue drag and playback, timed lyrics, playlists, search, collection grouping, IndexedDB import, reload, settings, RTL, touch and nine viewport sizes.');
} catch(error) {
  console.error('Browser errors:',errors);
  if(output)await page.screenshot({path:resolve(output,'Spindle-test-failure.png')}).catch(()=>{});
  throw error;
} finally {
  await browser.close();
  await new Promise(resolve=>server.close(resolve));
}
