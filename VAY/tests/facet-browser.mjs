import assert from 'node:assert/strict';
import {once} from 'node:events';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {chromium} from 'playwright-core';
import {parse} from '../src/language.mjs';
import {web} from '../src/build.mjs';

const [entry,linuxUrl]=process.argv.slice(2);
const sample=await readFile(entry);
const full=await web(parse('@A.Cn{}Zr{"","diamond","#aaf077","React scene"}Hd{"React example","Exercise the shared renderer"}'));
const server=createServer((request,response)=>{
  const path=new URL(request.url,'http://127.0.0.1').pathname;
  if (path==='/'||path==='/full') response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(path==='/'?sample:full);
  else response.writeHead(204).end();
}).listen(0,'127.0.0.1');
await once(server,'listening');
server.unref();
const origin='http://127.0.0.1:'+server.address().port;
const browser=await chromium.launch({executablePath:process.env.XNY_BROWSER,
  args:['--no-proxy-server','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
const errors=[];
const output=process.env.XNY_SCREENSHOTS;
try {
  const page=await browser.newPage({viewport:{width:1440,height:950}});
  page.setDefaultTimeout(15000);
  page.on('pageerror',error=>errors.push(error.message));
  page.on('console',message=>{if(message.type()==='error') errors.push(message.text());});
  await page.goto(origin);
  const torus=page.getByRole('img',{name:'Interactive 3D torus'});
  await torus.waitFor();
  assert.equal(await torus.getAttribute('data-xny-renderer'),'webgl');
  await page.getByText('WEBGL / 1,008 TRIANGLES',{exact:true}).waitFor();
  const running=await page.locator('[data-xny-el~="sample"]').evaluate(node=>node.getAnimations().length);
  assert.equal(running,2);
  if (output) await page.screenshot({path:resolve(output,'Facet-desktop.png'),animations:'disabled'});

  await page.emulateMedia({reducedMotion:'reduce'});
  assert.equal(await page.locator('[data-xny-el~="sample"]').evaluate(node=>node.getAnimations().length),0);
  await torus.focus();
  const before=await torus.screenshot();
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowUp');
  await page.waitForTimeout(70);
  const after=await torus.screenshot();
  assert.notDeepEqual(before,after);
  await page.getByRole('button',{name:'Diamond'}).click();
  await page.getByRole('img',{name:'Interactive 3D diamond'}).waitFor();
  await page.getByText('WEBGL / 12 TRIANGLES',{exact:true}).waitFor();
  assert.equal(await torus.count(),0);
  for (const width of [320,390,540,760,761,960,1280,1440]) {
    await page.setViewportSize({width,height:900});
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Overflow at '+width);
    if(width===390&&output) await page.screenshot({path:resolve(output,'Facet-mobile.png'),fullPage:true,animations:'disabled'});
  }
  await page.goto(origin+'/full');
  await page.getByRole('heading',{name:'React example'}).waitFor();
  const react=page.getByRole('img',{name:'React scene'});
  await react.and(page.locator('[data-xny-renderer=webgl]')).waitFor();
  await page.goto(linuxUrl);
  await page.getByRole('img',{name:'Interactive 3D torus'}).waitFor();
  assert.equal(await torus.getAttribute('data-xny-renderer'),'webgl');
  await page.getByRole('button',{name:'Cube'}).click();
  await page.getByRole('img',{name:'Interactive 3D cube'}).waitFor();
  assert.deepEqual(errors,[]);
} finally { await browser.close(); }

const fallback=await chromium.launch({executablePath:process.env.XNY_BROWSER,args:['--disable-webgl','--no-proxy-server']});
try {
  const page=await fallback.newPage({reducedMotion:'reduce'});
  await page.goto(origin);
  const canvas=page.getByRole('img',{name:'Interactive 3D torus'});
  await canvas.waitFor();
  assert.equal(await canvas.getAttribute('data-xny-renderer'),'canvas2d');
  await page.waitForFunction(()=>{
    const node=document.querySelector('canvas[data-xny-renderer=canvas2d]');
    return node && node.getContext('2d').getImageData(0,0,node.width,node.height).data.some(value=>value!==0);
  });
  await page.getByText('CANVAS 2D / 1,008 TRIANGLES',{exact:true}).waitFor();
  console.log('Facet passed WebGL and Canvas 2D, reduced motion, two renderers, Linux loopback application and eight widths.');
} finally {
  await fallback.close();
  await new Promise(resolve=>server.close(resolve));
}
