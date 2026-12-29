import assert from 'node:assert/strict';
import test from 'node:test';
import {mkdtemp, rm, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {lowerCompanion} from '../src/compact-language.mjs';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

test('compact styles lower fluid grids, frames, split regions and breakpoints', () => {
  const input = '!xty\n.cards | fit:180px/12px\n.rail | split:200px\n.card | frame:9px; p:12px\n@<=700\n.cards | cols:1/6px\n@end';
  const css = lowerCompanion(input,'css');
  assert.match(css,/repeat\(auto-fit,minmax\(min\(100%,180px\),1fr\)\);gap:12px/);
  assert.match(css,/\.rail\{display:grid;grid-template-columns:200px minmax\(0,1fr\)\}/);
  assert.match(css,/\.card\{min-width:0;background:var\(--x-frame-fill,#fff\);.*border-radius:9px;padding:12px\}/);
  assert.match(css,/@media \(width <= 700px\)\{\n\.cards\{display:grid;grid-template-columns:repeat\(1,minmax\(0,1fr\)\);gap:6px\}/);
  assert.equal(css.split('\n').length,input.split('\n').length);
});

test('compact scripts support declarations, imported signals, functions, events and data blocks', () => {
  const source = `!xty
co-q=0
fn-sum(rows)
le-total=0
each row in rows
if row.valid
do total += row.value
else
do total += 0
end
end
re total
end
tab-rows value valid title
3 | true | "Pipe | text"
end
cfg-model
label:'Count'; seed:rows
end
on click root -> q = sum(model.seed)
on input @search -> q = event.target.value`;
  const result = lowerCompanion(source,'js');
  assert.match(result,/const q=0;/);
  assert.match(result,/for\(const row of rows\)/);
  assert.match(result,/"title":"Pipe \| text"/);
  assert.match(result,/const model=\{\nlabel:'Count',seed:rows,/);
  assert.match(result,/\(root\).addEventListener\("click",\(event\)=>\{q = sum\(model.seed\)\}\)/);
  assert.match(result,/querySelector\("[^\n]*search/);
  assert.equal(result.split('\n').length,source.split('\n').length);
});

test('compact dialect is opt-in and reports line-specific errors', () => {
  assert.equal(lowerCompanion('const q = 1;','js'),'const q = 1;');
  assert.equal(lowerCompanion('.x{display:grid}','css'),'.x{display:grid}');
  for (const [mode,source] of [
    ['css','!xty\n.x | cols:0'], ['css','!xty\n@<=640'],
    ['js','!xty\nelse'], ['js','!xty\ntab-values __proto__ bad']
  ]) assert.throws(() => lowerCompanion(source,mode),{line:2});
});

test('compiler bundles compact script, styles and optional board kit', async t => {
  const folder = await mkdtemp(join(tmpdir(),'xty-compact-'));
  t.after(() => rm(folder,{recursive:true,force:true}));
  await writeFile(join(folder,'skin.xtyc'),'!xty\nkit board\n.x | frame:12px; c:teal');
  await writeFile(join(folder,'script.xtys'),'!xty\nuse ready find from ui\naw ready()\nco-q = find("title")\ndo q.textContent = "Compact result"');
  const ir = parse('@A.Cn{}Ys{"./skin.xtyc"}Yj{"./script.xtys"}El{"h1","x title","Demo"}');
  const html = await web(ir,{sourceDirectory:folder});
  assert.match(html,/@layer xty-widgets/);
  assert.match(html,/Compact result/);
  await writeFile(join(folder,'script.xtys'),'!xty\nco-? = 0');
  await assert.rejects(() => web(ir,{sourceDirectory:folder}),{code:'XNY-E021',line:2});
});
