import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';

const [productionPath,debugPath]=process.argv.slice(2);
const [production,debug]=await Promise.all([readFile(productionPath),readFile(debugPath)]);
const server=createServer((request,response)=>{
  response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(request.url==='/debug'?debug:production);
}).listen(0,'127.0.0.1');
await once(server,'listening');
server.unref();
const origin='http://127.0.0.1:'+server.address().port;
const browser=await chromium.launch({executablePath:process.env.XNY_BROWSER,args:['--no-proxy-server']});
const errors=[];
const output=process.env.XNY_SCREENSHOTS;
try {
  const page=await browser.newPage({viewport:{width:1440,height:950}});
  page.setDefaultTimeout(15000);
  page.on('pageerror',error=>errors.push(error.message));
  await page.goto(origin+'/debug');
  const list=page.getByRole('listbox',{name:'Record list'});
  const grid=page.getByRole('listbox',{name:'Record grid'});
  await list.getByRole('option',{name:'Record 000001',exact:true}).waitFor();
  const topRows=await list.getByRole('option').count();
  assert.ok(topRows<=16);
  await list.press('End');
  const last=list.getByRole('option',{name:'Record 100000',exact:true});
  await last.waitFor();
  assert.equal(await last.getAttribute('aria-posinset'),'100000');
  assert.equal(await last.getAttribute('aria-setsize'),'100000');
  assert.equal(await last.getAttribute('aria-selected'),'true');
  await list.press('Enter');
  await page.getByText('Record 100000 selected',{exact:true}).waitFor();
  await list.press('Home');
  await list.getByRole('option',{name:'Record 000001',exact:true}).waitFor();

  await page.getByRole('button',{name:'Grid',exact:true}).click();
  await grid.getByRole('option',{name:'Record 000002',exact:true}).waitFor();
  const second=grid.getByRole('option',{name:'Record 000002',exact:true});
  assert.equal(await second.evaluate(row=>row.style.transform),'translateY(0px)');
  await grid.press('End');
  await grid.getByRole('option',{name:'Record 100000',exact:true}).waitFor();
  await grid.press('Space');
  await page.getByText('Record 100000 selected',{exact:true}).waitFor();
  assert.ok(await grid.getByRole('option').count()<100);
  await grid.press('Home');

  await page.getByRole('button',{name:'Pause',exact:true}).click();
  await page.getByRole('slider',{name:'Motion position'}).fill('50');
  await page.waitForFunction(()=>{
    const animation=document.querySelector('[data-xny-el~="tile"]').getAnimations()[0];
    return animation?.playState==='paused' && Math.abs(animation.currentTime-800)<1;
  });
  const trace=await page.locator('#root').evaluate(root=>root.xnyDiagnostics.snapshot());
  for (const type of ['ready','button','state','window']) assert.ok(trace.some(event=>event.type===type),type);
  const buffer=await page.locator('#root').evaluate(root=>{
    const button=root.querySelector('[data-xny-el~="pause"]');
    for(let i=0;i<140;i++) button.click();
    const events=root.xnyDiagnostics.snapshot();
    const result={capacity:root.xnyDiagnostics.capacity,size:events.length,first:events[0].sequence};
    root.xnyDiagnostics.clear();
    return {...result,cleared:root.xnyDiagnostics.snapshot().length};
  });
  assert.equal(buffer.size,128);
  assert.equal(buffer.size,buffer.capacity);
  assert.ok(buffer.first>1);
  assert.equal(buffer.cleared,0);

  const mobile=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2,reducedMotion:'reduce'});
  mobile.on('pageerror',error=>errors.push(error.message));
  await mobile.goto(origin);
  await mobile.getByRole('button',{name:'Grid',exact:true}).tap();
  const mobileGrid=mobile.getByRole('listbox',{name:'Record grid'});
  await mobileGrid.getByRole('option',{name:'Record 000003',exact:true}).waitFor();
  assert.equal(await mobileGrid.getByRole('option',{name:'Record 000003',exact:true}).evaluate(row=>row.style.transform),'translateY(56px)');
  assert.equal(await mobile.locator('#root').evaluate(root=>root.xnyDiagnostics===undefined),true);
  assert.equal(await mobile.locator('[data-xny-el~="tile"]').evaluate(tile=>tile.getAnimations().length),0);
  await mobile.getByRole('button',{name:'Pause',exact:true}).tap();

  await page.goto(origin);
  await page.getByRole('listbox',{name:'Record list'}).getByRole('option').first().waitFor();
  if (output) {
    await page.screenshot({path:resolve(output,'IndexLab-desktop.png'),animations:'disabled'});
    await mobile.screenshot({path:resolve(output,'IndexLab-mobile.png'),fullPage:true});
  }
  for(const width of [320,390,540,768,960,1280,1440]) {
    await page.setViewportSize({width,height:950});
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Overflow at '+width);
  }
  assert.deepEqual(errors,[]);
  console.log('Index Lab Chromium passed desktop and touch, seven widths, 100000 records with '+topRows+' mounted at the top, motion seek, reduced motion and debug isolation.');
} finally {
  await browser.close();
  await new Promise(resolve=>server.close(resolve));
}
