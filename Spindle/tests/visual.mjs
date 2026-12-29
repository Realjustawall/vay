import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {createRequire} from 'node:module';
import {fileURLToPath} from 'node:url';
const require=createRequire(new URL('../../VAY/package.json',import.meta.url));
const {chromium}=require('playwright-core');
const browser=await chromium.launch({executablePath:process.env.XNY_BROWSER??'/usr/bin/chromium',args:['--no-proxy-server']});
const dimensions=[
  ['desktop',{viewport:{width:1440,height:960}}],
  ['mobile',{viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2,reducedMotion:'reduce'}],
];
try {
  for(const [name,settings] of dimensions) {
    const page=await browser.newPage(settings);
    const origin='http://127.0.0.1:39733/';
    await page.route(origin,route=>route.fulfill({
      contentType:'text/html; charset=utf-8',
      path:fileURLToPath(new URL('../dist/spindle.html',import.meta.url))
    }));
    await page.goto(origin);
    await page.getByRole('option').first().waitFor();
    await page.evaluate(async()=>{
      await document.fonts.ready;
      await Promise.all([...document.querySelectorAll('.record-sleeve img')].map(image=>image.decode()));
    });
    const recent=await page.screenshot({animations:'disabled'});
    const prior=await readFile(new URL('./baselines/Spindle-'+name+'.png',import.meta.url));
    const score=await page.evaluate(async images=>{
      async function decode(data) {
        const bytes=Uint8Array.from(atob(data),letter=>letter.charCodeAt(0));
        const bitmap=await createImageBitmap(new Blob([bytes],{type:'image/png'}));
        const ctx=new OffscreenCanvas(bitmap.width,bitmap.height).getContext('2d');
        ctx.drawImage(bitmap,0,0);
        return ctx.getImageData(0,0,bitmap.width,bitmap.height);
      }
      const [a,b]=await Promise.all(images.map(decode));
      if(a.width!==b.width||a.height!==b.height)return 1;
      let total=0;
      for(let i=0;i<a.data.length;i+=4)for(let j=0;j<3;j++)total+=Math.abs(a.data[i+j]-b.data[i+j]);
      return total/(a.width*a.height*3*255);
    },[recent.toString('base64'),prior.toString('base64')]);
    assert.ok(score<=.012,'Screenshot differs from the Spindle baseline at '+name+': '+score);
    console.log(name+' screenshot difference: '+score.toFixed(5));
    await page.close();
  }
} finally {
  await browser.close();
}
