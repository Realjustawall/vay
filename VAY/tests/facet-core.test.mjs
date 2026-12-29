import assert from 'node:assert/strict';
import test from 'node:test';
import {cp,mkdtemp,mkdir,rm,writeFile,symlink} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {compileAnimation} from '../src/animation-source.mjs';
import {lowerCompanion} from '../src/compact-language.mjs';
import {encode,decode} from '../src/binary.mjs';
import {parse,format} from '../src/language.mjs';
import {toTokens,fromTokens,toModelBundle,fromModelBundle} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {loadProgram} from '../src/input.mjs';
import {sceneMesh,rotateScene} from '../src/scene-mesh.mjs';
import {web} from '../src/build.mjs';

const motion='!xnya\nmotion fade 300 out once\nat 0 | opacity 0\nat 100 | opacity 1\nend\n';
const spin='motion spin 1000 linear alternate\nat 0 | ry -20\nat 100 | ry 20\nend\n';

test('XNYA composes independent typed tracks with reduced-motion fallback and line diagnostics', ()=>{
  const css=compileAnimation(motion+spin+'apply item fade,spin','scoped');
  assert.match(css,/@keyframes scoped-spin\{0%\{rotate:y -20deg\}/);
  assert.match(css,/animation:scoped-fade 300ms ease-out 1 normal both,scoped-spin/);
  assert.match(css,/prefers-reduced-motion:reduce/);
  assert.throws(()=>compileAnimation(motion+spin+'apply item fade,fade','scoped'), error=>
    error.line===10 && /same property/.test(error.message));
  assert.throws(()=>compileAnimation(motion.replace('opacity 0','opacity 0}evil{')+'apply item fade','scoped'), error=>
    error.line===3 && /animation property/.test(error.message));
  assert.match(lowerCompanion('!xty\ntheme ink\n@box lab <=640\n$grid | cols:1\n@end','css'),
    /@import "vay:theme-ink";\s+@container lab \(width <= 640px\)/);
});

test('named VAY libraries expand components, and local JavaScript libraries bundle with source maps', async t=>{
  const root=await mkdtemp(join(tmpdir(),'xny-library-'));
  t.after(()=>rm(root,{recursive:true,force:true}));
  await mkdir(join(root,'shared'));
  const entry=join(root,'app.vay');
  await writeFile(entry,'@A.Cn{}Ya{"./motion.vaya"}Yj{"./entry.vays"}Xi{"./shared/ui.vaylib#view","first","{}"}');
  await writeFile(join(root,'shared/ui.vaylib'),'!vaylib\nexport view "./view.vay"\n');
  await writeFile(join(root,'shared/view.vay'),'@A.Bx{"div","item"}Zr{"","torus","#559966","Scene"}Ge{}');
  await writeFile(join(root,'entry.vays'),'!vay\nuse title from "./label.vayjslib"\ndo document.title=title\n');
  await writeFile(join(root,'label.vayjslib'),'export const title="Library";');
  await writeFile(join(root,'motion.vaya'),motion.replace('!xnya','!vaya')+'apply item fade');
  let components;
  const ir=await loadProgram(entry,{report:files=>{components=files;}});
  assert.deepEqual(components,['shared/ui.vaylib','shared/view.vay']);
  const source=format(ir);
  for (const result of [parse(source),decode(encode(ir)),fromTokens(toTokens(ir),appCapabilities),
    fromModelBundle(toModelBundle(ir),appCapabilities)]) assert.deepEqual(result,ir);
  let report;
  const html=await web(ir,{sourceDirectory:root,debug:true,report:value=>{report=value;}});
  assert.match(html,/sourceMappingURL=data:/);
  const moved=await mkdtemp(join(tmpdir(),'xny-library-moved-'));
  t.after(()=>rm(moved,{recursive:true,force:true}));
  await cp(root,moved,{recursive:true});
  assert.equal(await web(ir,{sourceDirectory:moved,debug:true}),html);
  assert.deepEqual(report.dependencies,['entry.vays','label.vayjslib','motion.vaya']);
  assert.equal(report.scene,true);
  assert.equal(report.renderer,'dom');
  await assert.rejects(()=>web(ir,{host:'linux',sourceDirectory:root}),/no authored scripts/);
  await assert.rejects(()=>web(ir,{host:'android',sourceDirectory:root}),/web and Linux/);
  await writeFile(join(root,'motion.vaya'),motion.replace('!xnya','!vaya').replace('opacity 0','opacity Q')+'apply item fade');
  await assert.rejects(()=>web(ir,{sourceDirectory:root}),error=>error.path==='motion.vaya' && error.line===3);
  await writeFile(entry,'@A.Cn{}Xi{"./shared/ui.vaylib#missing","first","{}"}');
  await assert.rejects(()=>loadProgram(entry),/Unknown component export/);
  await writeFile(join(root,'shared/ui.vaylib'),'!vaylib\nexport view "./escape.vay"');
  await symlink(join(root,'..','xny-nonexistent-asset'),join(root,'shared','escape.vay'));
  await writeFile(entry,'@A.Cn{}Xi{"./shared/ui.vaylib#view","first","{}"}');
  await assert.rejects(()=>loadProgram(entry),/could not be opened/);
});

test('solid meshes contain finite geometry and rotation preserves length', ()=>{
  for(const [shape,count] of [['cube',12],['diamond',12],['torus',1008]]) {
    const mesh=sceneMesh(shape);
    assert.equal(mesh.length,count);
    assert.ok(mesh.every(face=>face.length===3&&face.every(v=>[...v.point,...v.normal].every(Number.isFinite))));
  }
  assert.ok(Math.abs(Math.hypot(...rotateScene([2,3,7],.52,1.8))-Math.hypot(2,3,7))<1e-10);
  assert.throws(()=>parse('@A.Cn{}Zr{"","missing","#556677","Solid"}'),/3D scene/);
});
