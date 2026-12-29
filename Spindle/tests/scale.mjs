import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {createRequire} from 'node:module';
const require=createRequire(new URL('../../VAY/package.json',import.meta.url));
const {chromium}=require('playwright-core');
const browser=await chromium.launch({executablePath:process.env.XNY_BROWSER??'/usr/bin/chromium',args:['--no-proxy-server']});
try {
  const page=await browser.newPage({viewport:{width:1440,height:950}});
  const errors=[];
  page.on('pageerror',error=>errors.push(error.message));
  const origin='http://127.0.0.1:39732/';
  await page.route(origin+'**',route=>route.fulfill({
    contentType:'text/html; charset=utf-8',
    ...(route.request().url().endsWith('/seed')?{body:'<!doctype html><title>Test data</title>'}:{path:new URL('../dist/spindle.html',import.meta.url).pathname})
  }));
  await page.goto(origin+'seed');
  await page.evaluate(async()=>{
    const db=await new Promise((resolve,reject)=>{
      const request=indexedDB.open('spindle-library',1);
      request.onupgradeneeded=()=>request.result.createObjectStore('tracks',{keyPath:'id'});
      request.onsuccess=()=>resolve(request.result);
      request.onerror=()=>reject(request.error);
    });
    for(let start=0;start<99997;start+=5000) {
      await new Promise((resolve,reject)=>{
        const tx=db.transaction('tracks','readwrite');
        const store=tx.objectStore('tracks');
        for(let i=start;i<Math.min(99997,start+5000);i++) {
          store.put({id:'local:test-'+i,title:'Fixture '+String(i+1).padStart(6,'0'),
            artist:'Artist '+Math.floor(i/10),album:'Album '+Math.floor(i/10),duration:24});
        }
        tx.oncomplete=resolve;
        tx.onabort=()=>reject(tx.error);
      });
    }
    db.close();
  });
  const began=performance.now();
  await page.goto(origin);
  const list=page.getByRole('listbox',{name:'Track results'});
  const count=page.locator('[data-xny-el~="view-count"]');
  await count.getByText('100,000 tracks',{exact:true}).waitFor({timeout:30000});
  const readyMs=Math.round(performance.now()-began);
  const visible=await list.getByRole('option').count();
  assert.ok(visible<25&&visible>0);
  await list.press('End');
  const last=list.getByRole('option').filter({hasText:'Fixture 099997'});
  await last.waitFor();
  assert.equal(await last.getAttribute('aria-posinset'),'100000');
  assert.equal(await last.getAttribute('aria-setsize'),'100000');
  const search=page.getByRole('searchbox',{name:'Search library'});
  const searchBegan=performance.now();
  await search.fill('Fixture 099997');
  await count.getByText('1 track',{exact:true}).waitFor();
  const searchMs=Math.round(performance.now()-searchBegan);
  await last.waitFor();
  await page.getByRole('button',{name:'Albums',exact:true}).click();
  await count.getByText('10,001',{exact:true}).waitFor();
  const albumCards=await page.getByRole('list',{name:'Albums and artists'}).getByRole('listitem').count();
  assert.ok(albumCards>0&&albumCards<100);
  assert.deepEqual(errors,[]);
  console.log(JSON.stringify({tracks:100000,albums:10001,initialTrackNodes:visible,mountedAlbumNodes:albumCards,readyMs,searchMs,kind:'synthetic metadata, one headless Chromium run'}));
} finally {
  await browser.close();
}
